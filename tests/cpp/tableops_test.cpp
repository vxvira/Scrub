// Tests for runtime/include/scrub/tableops.hpp: selection, sorting, grouping, aggregation, joins, reshaping,
// randomized cross-checks against reference implementations, and the 10M-row timing run.
#include <scrub/tableops.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <random>
#include <set>

#define SCRUB_NO_MAIN
#include "check.hpp"
using namespace scrub;

namespace {

using VF = std::vector<f64>;
using VI = std::vector<i64>;
using VS = std::vector<std::string>;

Table mk(std::vector<Column> cols) { return make_table("t", std::move(cols)); }

VF F(const Column& c) { VF v; for (i64 i = 0; i < c.rows; ++i) v.push_back(c.get_f64(i)); return v; }
VI I(const Column& c) { VI v; for (i64 i = 0; i < c.rows; ++i) v.push_back(c.get_i64(i)); return v; }
VS S(const Column& c) { VS v; for (i64 i = 0; i < c.rows; ++i) v.emplace_back(c.get_text(i)); return v; }

bool eqf(const VF& a, const VF& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!(a[i] == b[i] || (std::isnan(a[i]) && std::isnan(b[i])))) return false;
  return true;
}
bool nearf(const VF& a, const VF& b, double tol) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!scrub_test::near(a[i], b[i], tol)) return false;
  return true;
}

template <class Fn>
bool throws(Fn&& f, const char* needle) {
  try { f(); } catch (const std::runtime_error& e) { return std::string(e.what()).find(needle) != std::string::npos; }
  return false;
}

std::vector<std::string> names(const Table& t) { std::vector<std::string> n; for (auto& c : t.cols) n.push_back(c.name); return n; }
std::vector<Dtype> dtypes(const Table& t) { std::vector<Dtype> d; for (auto& c : t.cols) d.push_back(c.dtype); return d; }
std::vector<i64> iota_rows(i64 n) { std::vector<i64> v(static_cast<std::size_t>(n)); std::iota(v.begin(), v.end(), i64{0}); return v; }

}  // namespace

// --- column helpers ------------------------------------------------------------------------------------------

TEST(column_builders) {
  Column f = make_f64_column("f", 4, [](i64 i) { return i * 0.5; });
  CHECK(F(f) == (VF{0, 0.5, 1, 1.5}) && f.dtype == Dtype::F64);
  Column n = make_i64_column("n", 3, [](i64 i) { return i * i; });
  CHECK(I(n) == (VI{0, 1, 4}) && n.dtype == Dtype::I64);
  Column tm = make_time_column("t", 2, [](i64 i) { return i * ns_per_sec; });
  CHECK(I(tm) == (VI{0, ns_per_sec}) && tm.dtype == Dtype::Time);
  Column b = make_bool_column("b", 4, [](i64 i) { return i % 2 == 0; });
  CHECK(I(b) == (VI{1, 0, 1, 0}) && b.dtype == Dtype::Bool);
  Column s = make_text_column("s", 3, [](i64 i) { return std::string(static_cast<std::size_t>(i) + 1, 'x'); });
  CHECK(S(s) == (VS{"x", "xx", "xxx"}));
  CHECK(make_f64_column("e", 0, [](i64) { return 1.0; }).rows == 0);
  VF src{1, 2, 3};
  Column cp = make_f64_column("c", std::span<const f64>(src));
  src[0] = 99;
  CHECK(F(cp) == (VF{1, 2, 3}));  // copied
  CHECK(F(make_f64_column("m", VF{4, 5})) == (VF{4, 5}));
  CHECK(S(make_text_column("v", VS{"a", "", "\xC3\xA9"})) == (VS{"a", "", "\xC3\xA9"}));
  CHECK(F(const_f64_column("k", 3, 2.5)) == (VF{2.5, 2.5, 2.5}));
  CHECK(I(const_i64_column("k", 2, -1)) == (VI{-1, -1}));
  CHECK(I(const_bool_column("k", 2, true)) == (VI{1, 1}));
  CHECK(S(const_text_column("k", 2, "ab")) == (VS{"ab", "ab"}));
  CHECK(const_text_column("k", 0, "ab").rows == 0);
  CHECK(renamed(f, "g").name == "g");
}

TEST(make_table_checks) {
  CHECK(throws([] { make_table("t", {Column::from_i64("a", {1, 2}), Column::from_i64("b", {1})}); }, "has 1 rows"));
  CHECK(throws([] { make_table("t", {Column::from_i64("a", {1}), Column::from_i64("a", {1})}); }, "duplicate column name 'a'"));
  Table e = make_table("t", {});
  CHECK(e.rows == 0 && e.cols.empty());
}

TEST(agg_to_column_conversions) {
  Column a = agg_to_column("a", Dtype::F64, std::vector<i64>{1, 2});
  CHECK(a.dtype == Dtype::F64 && F(a) == (VF{1, 2}));
  Column b = agg_to_column("b", Dtype::I64, std::vector<double>{1.9, -2.9});
  CHECK(b.dtype == Dtype::I64 && I(b) == (VI{1, -2}));
  Column c = agg_to_column("c", Dtype::Bool, std::vector<int>{0, 5});
  CHECK(c.dtype == Dtype::Bool && I(c) == (VI{0, 1}));
  Column d = agg_to_column("d", Dtype::Text, VS{"x", "y"});
  CHECK(S(d) == (VS{"x", "y"}));
  Column e = agg_to_column("e", Dtype::Time, std::vector<i64>{5});
  CHECK(e.dtype == Dtype::Time);
  Column f = agg_to_column("f", Dtype::F32, std::vector<double>{0.5});
  CHECK(f.dtype == Dtype::F32 && f.get_f64(0) == 0.5);
  CHECK(throws([] { agg_to_column("x", Dtype::Text, std::vector<i64>{1}); }, "text column"));
  CHECK(throws([] { agg_to_column("x", Dtype::I64, VS{"a"}); }, "non-text"));
}

TEST(cast_and_concat_columns) {
  Column i32 = Column::owned_fixed<std::int32_t>("a", Dtype::I32, {1, -2});
  CHECK(cast_column(i32, Dtype::I64).dtype == Dtype::I64 && I(cast_column(i32, Dtype::I64)) == (VI{1, -2}));
  CHECK(F(cast_column(i32, Dtype::F64)) == (VF{1, -2}));
  CHECK(F(cast_column(Column::from_i64("a", {1, 2}), Dtype::F64)) == (VF{1, 2}));
  CHECK(F(cast_column(Column::from_bool("a", {1, 0}), Dtype::F64)) == (VF{1, 0}));
  CHECK(throws([] { cast_column(Column::from_text("a", {"x"}), Dtype::F64); }, "cannot convert"));
  CHECK(throws([] { cast_column(Column::from_f64("a", {1}), Dtype::I64); }, "cannot convert"));
  Column x = Column::from_i64("x", {1, 2}), y = Column::from_f64("x", {2.5});
  Column z = concat_columns({&x, &y});
  CHECK(z.dtype == Dtype::F64 && F(z) == (VF{1, 2, 2.5}));
  Column s1 = Column::from_text("s", {"a", "bb"}), s2 = Column::from_text("s", {"", "\xC3\xA9"});
  CHECK(S(concat_columns({&s1, &s2})) == (VS{"a", "bb", "", "\xC3\xA9"}));
  CHECK(throws([&] { concat_columns({&x, &s1}); }, "int in one table but text"));
  // concat of views: offsets of a sliced text column do not start at zero
  Column sv = slice_column(Column::from_text("s", {"aa", "bb", "cc", "dd"}), 1, 2);
  CHECK(S(concat_columns({&sv, &s1})) == (VS{"bb", "cc", "a", "bb"}));
}

// --- selection ---------------------------------------------------------------------------------------------

TEST(head_tail_slice_are_views) {
  Table t = mk({Column::from_i64("a", {1, 2, 3, 4, 5}), Column::from_text("s", {"a", "b", "c", "d", "e"})});
  Table h = head(t, 2);
  CHECK(h.rows == 2 && I(h.at("a")) == (VI{1, 2}) && S(h.at("s")) == (VS{"a", "b"}));
  CHECK(h.at("a").data == t.at("a").data && h.at("a").owner == t.at("a").owner);
  Table tl = tail(t, 2);
  CHECK(I(tl.at("a")) == (VI{4, 5}) && S(tl.at("s")) == (VS{"d", "e"}));
  CHECK(tl.at("a").data == static_cast<const i64*>(t.at("a").data) + 3);
  CHECK(tl.at("s").bytes == t.at("s").bytes);
  CHECK(head(t, 99).rows == 5 && head(t, 0).rows == 0 && tail(t, 0).rows == 0 && tail(t, 99).rows == 5);
  CHECK(names(head(t, 0)) == (VS{"a", "s"}));
  CHECK(throws([&] { head(t, -1); }, "cannot be negative"));
  CHECK(throws([&] { tail(t, -3); }, "cannot be negative"));
  Table m = slice_table(t, 1, 3);
  CHECK(I(m.at("a")) == (VI{2, 3, 4}) && S(m.at("s")) == (VS{"b", "c", "d"}));
  Table mm = slice_table(m, 1, 2);  // view of a view
  CHECK(I(mm.at("a")) == (VI{3, 4}) && S(mm.at("s")) == (VS{"c", "d"}));
  CHECK(throws([&] { slice_table(t, 3, 5); }, "outside table"));
  CHECK(throws([&] { slice_table(t, -1, 2); }, "outside table"));
  CHECK(slice_table(t, 5, 0).rows == 0);
  // a view keeps its source alive
  Table v;
  {
    Table local = mk({Column::from_f64("x", {1, 2, 3}), Column::from_text("s", {"p", "q", "r"})});
    v = tail(local, 2);
  }
  CHECK(F(v.at("x")) == (VF{2, 3}) && S(v.at("s")) == (VS{"q", "r"}));
}

TEST(take_gather_and_views) {
  Table t = mk({Column::from_i64("a", {10, 20, 30, 40}), Column::from_text("s", {"w", "x", "\xC3\xA9", ""}), Column::from_bool("b", {1, 0, 1, 0}),
                Column::from_f64("f", {0.5, NaN, 2, 3}), Column::from_time("tm", {1, 2, 3, 4})});
  VI idx{3, 0, 0, 2};
  Table g = take(t, idx);
  CHECK(g.rows == 4 && I(g.at("a")) == (VI{40, 10, 10, 30}));
  CHECK(S(g.at("s")) == (VS{"", "w", "w", "\xC3\xA9"}));
  CHECK(I(g.at("b")) == (VI{0, 1, 1, 1}) && eqf(F(g.at("f")), VF{3, 0.5, 0.5, 2}) && I(g.at("tm")) == (VI{4, 1, 1, 3}));
  CHECK(g.at("a").data != t.at("a").data);
  Table c = take(t, VI{1, 2});  // contiguous ascending run -> view
  CHECK(I(c.at("a")) == (VI{20, 30}) && c.at("a").data == static_cast<const i64*>(t.at("a").data) + 1);
  Table e = take(t, VI{});
  CHECK(e.rows == 0 && e.cols.size() == 5 && e.at("s").rows == 0);
  CHECK(throws([&] { take(t, VI{0, 4}); }, "row 4 is out of range"));
  CHECK(throws([&] { take(t, VI{-1}); }, "row -1 is out of range"));
  // nullable take fills
  Table n = take_nullable(t, VI{1, -1, 3});
  CHECK(I(n.at("a")) == (VI{20, 0, 40}) && S(n.at("s")) == (VS{"x", "", ""}) && I(n.at("b")) == (VI{0, 0, 0}));
  CHECK(eqf(F(n.at("f")), VF{NaN, NaN, 3}) && I(n.at("tm")) == (VI{2, 0, 4}));
  CHECK(throws([&] { take_nullable(t, VI{4}); }, "out of range"));
  // text gather out of a column that has an empty string and a view offset
  Column sv = slice_column(Column::from_text("s", {"aa", "", "cc", "dd"}), 1, 3);
  CHECK(S(take_column(sv, VI{2, 1, 0})) == (VS{"dd", "cc", ""}));
}

TEST(filter_variants) {
  Table t = mk({Column::from_i64("a", {1, 2, 3, 4, 5}), Column::from_text("s", {"a", "b", "c", "d", "e"})});
  std::vector<std::uint8_t> m{1, 0, 1, 0, 1};
  Table f = filter_mask(t, m);
  CHECK(I(f.at("a")) == (VI{1, 3, 5}) && S(f.at("s")) == (VS{"a", "c", "e"}));
  std::vector<std::uint8_t> all(5, 1), none(5, 0);
  CHECK(filter_mask(t, all).at("a").data == t.at("a").data);  // nothing dropped: shared
  Table z = filter_mask(t, none);
  CHECK(z.rows == 0 && z.cols.size() == 2);
  std::vector<std::uint8_t> run{0, 1, 1, 1, 0};
  Table r = filter_mask(t, run);
  CHECK(I(r.at("a")) == (VI{2, 3, 4}) && r.at("a").data == static_cast<const i64*>(t.at("a").data) + 1);  // contiguous -> view
  CHECK(throws([&] { filter_mask(t, std::vector<std::uint8_t>(3, 1)); }, "5 rows"));
  Table lam = filter_rows(t, [&](i64 i) { return t.at("a").get_i64(i) % 2 == 0; });
  CHECK(I(lam.at("a")) == (VI{2, 4}));
  Column cond = Column::from_bool("c", {0, 0, 1, 1, 0});
  CHECK(I(filter_column(t, cond).at("a")) == (VI{3, 4}));
  CHECK(throws([&] { filter_column(t, t.at("a")); }, "expected bool"));
  Table empty = mk({Column::from_i64("a", {})});
  CHECK(filter_mask(empty, std::vector<std::uint8_t>{}).rows == 0);
}

// --- sorting -----------------------------------------------------------------------------------------------

TEST(sort_stability_and_ties) {
  Table t = mk({Column::from_i64("k", {2, 1, 2, 1, 2}), Column::from_i64("id", {0, 1, 2, 3, 4})});
  CHECK(sort_order(t, {{"k", false}}) == (VI{1, 3, 0, 2, 4}));
  CHECK(sort_order(t, {{"k", true}}) == (VI{0, 2, 4, 1, 3}));
  CHECK(I(sort_by(t, "k").at("id")) == (VI{1, 3, 0, 2, 4}));
  CHECK(I(sort_by(t, "k", true).at("id")) == (VI{0, 2, 4, 1, 3}));
  // already sorted: result is a zero-copy view
  Table s = mk({Column::from_i64("k", {1, 2, 3})});
  CHECK(sort_by(s, "k").at("k").data == s.at("k").data);
}

TEST(sort_nan_last_both_directions) {
  Table t = mk({Column::from_f64("x", {3, NaN, 1, NaN, 2}), Column::from_i64("id", {0, 1, 2, 3, 4})});
  CHECK(sort_order(t, {{"x", false}}) == (VI{2, 4, 0, 1, 3}));
  CHECK(sort_order(t, {{"x", true}}) == (VI{0, 4, 2, 1, 3}));
  Table inf = mk({Column::from_f64("x", {Inf, -Inf, NaN, 0, 1e308})});
  CHECK(sort_order(inf, {{"x", false}}) == (VI{1, 3, 4, 0, 2}));
  CHECK(sort_order(inf, {{"x", true}}) == (VI{0, 4, 3, 1, 2}));
  Table z = mk({Column::from_f64("x", {0.0, -0.0, 0.0, -1})});  // -0.0 ties with 0.0
  CHECK(sort_order(z, {{"x", false}}) == (VI{3, 0, 1, 2}));
  CHECK(sort_order(z, {{"x", true}}) == (VI{0, 1, 2, 3}));
  Table f32 = mk({Column::owned_fixed<float>("x", Dtype::F32, {2.f, std::numeric_limits<float>::quiet_NaN(), -1.f})});
  CHECK(sort_order(f32, {{"x", false}}) == (VI{2, 0, 1}));
}

TEST(sort_int_bool_time_extremes) {
  Table t = mk({Column::from_i64("x", {0, INT64_MAX, INT64_MIN, -1, 1})});
  CHECK(sort_order(t, {{"x", false}}) == (VI{2, 3, 0, 4, 1}));
  CHECK(sort_order(t, {{"x", true}}) == (VI{1, 4, 0, 3, 2}));
  Table b = mk({Column::from_bool("x", {1, 0, 1, 0})});
  CHECK(sort_order(b, {{"x", false}}) == (VI{1, 3, 0, 2}));
  CHECK(sort_order(b, {{"x", true}}) == (VI{0, 2, 1, 3}));
  Table tm = mk({Column::from_time("x", {5, -5, 0})});
  CHECK(sort_order(tm, {{"x", false}}) == (VI{1, 2, 0}));
  Table i32 = mk({Column::owned_fixed<std::int32_t>("x", Dtype::I32, {5, -5, 0})});
  CHECK(sort_order(i32, {{"x", true}}) == (VI{0, 2, 1}));
}

TEST(sort_text_bytes_and_multikey) {
  Table t = mk({Column::from_text("s", {"b", "B", "a", "\xC3\xA9", "", "ab", "a"})});
  CHECK(sort_order(t, {{"s", false}}) == (VI{4, 1, 2, 6, 5, 0, 3}));
  CHECK(sort_order(t, {{"s", true}}) == (VI{3, 0, 5, 2, 6, 1, 4}));
  // long strings sharing an 8-byte prefix, and embedded NULs
  Table lg = mk({Column::from_text("s", {"abcdefgh2", "abcdefgh1", "abcdefgh", std::string("abcdefgh\0b", 10), std::string("abcdefgh\0a", 10)})});
  CHECK(sort_order(lg, {{"s", false}}) == (VI{2, 4, 3, 1, 0}));
  CHECK(sort_order(lg, {{"s", true}}) == (VI{0, 1, 3, 4, 2}));
  Table m = mk({Column::from_text("side", {"buy", "sell", "buy", "sell", "buy"}), Column::from_i64("qty", {1, 5, 3, 5, 3})});
  CHECK(sort_order(m, {{"side", false}, {"qty", true}}) == (VI{2, 4, 0, 1, 3}));
  CHECK(sort_order(m, {{"qty", true}, {"side", false}}) == (VI{1, 3, 2, 4, 0}));  // qty 5 (sell,sell), qty 3 (buy,buy), qty 1
  Table n = mk({Column::from_i64("a", {1, 1, 0, 0, 1}), Column::from_f64("b", {2, 1, 9, NaN, 1})});
  CHECK(sort_order(n, {{"a", false}, {"b", false}}) == (VI{2, 3, 1, 4, 0}));
  CHECK(sort_order(n, {{"a", true}, {"b", true}}) == (VI{0, 1, 4, 2, 3}));
}

TEST(sort_errors_and_edges) {
  Table t = mk({Column::from_i64("a", {3, 1})});
  CHECK(throws([&] { sort_order(t, {}); }, "at least one column"));
  CHECK(throws([&] { sort_order(t, {{"nope", false}}); }, "no column named 'nope'"));
  Table e = mk({Column::from_i64("a", {})});
  CHECK(sort_order(e, {{"a", false}}).empty());
  CHECK(sort_by(e, "a").rows == 0);
  Table one = mk({Column::from_text("a", {"x"})});
  CHECK(sort_order(one, {{"a", true}}) == (VI{0}));
}

namespace {
// Reference comparator: -1/0/1 in final order (NaN last regardless of direction).
int ref_cmp(const Column& c, bool desc, i64 a, i64 b) {
  int r;
  if (c.is_text()) {
    r = c.get_text(a).compare(c.get_text(b));
    r = r < 0 ? -1 : (r > 0 ? 1 : 0);
  } else if (c.dtype == Dtype::F64) {
    const double x = c.get_f64(a), y = c.get_f64(b);
    if (std::isnan(x) || std::isnan(y)) return std::isnan(x) ? (std::isnan(y) ? 0 : 1) : -1;
    r = x < y ? -1 : (x > y ? 1 : 0);
  } else {
    const i64 x = c.get_i64(a), y = c.get_i64(b);
    r = x < y ? -1 : (x > y ? 1 : 0);
  }
  return desc ? -r : r;
}
}  // namespace

TEST(sort_random_cross_check) {
  std::mt19937_64 rng(2024);
  for (int iter = 0; iter < 40; ++iter) {
    const i64 n = (iter < 20) ? static_cast<i64>(rng() % 300) : 3000 + static_cast<i64>(rng() % 6000);  // small path and radix path
    std::vector<f64> f(static_cast<std::size_t>(n));
    std::vector<i64> i1(static_cast<std::size_t>(n)), i2(static_cast<std::size_t>(n)), tm(static_cast<std::size_t>(n));
    std::vector<std::uint8_t> bo(static_cast<std::size_t>(n));
    VS s(static_cast<std::size_t>(n));
    static const char* words[] = {"alpha", "alphabet", "beta", "", "\xC3\xA9t\xC3\xA9", "Zed", "abcdefghijk", "abcdefghijl", "z"};
    for (i64 k = 0; k < n; ++k) {
      const std::size_t j = static_cast<std::size_t>(k);
      const auto r = rng();
      f[j] = (r % 7 == 0) ? NaN : (r % 11 == 0 ? -0.0 : static_cast<f64>(static_cast<std::int64_t>(r % 41) - 20) / 4.0);
      i1[j] = static_cast<i64>(rng() % 9) - 4;
      i2[j] = (rng() % 13 == 0) ? INT64_MIN : (rng() % 17 == 0 ? INT64_MAX : static_cast<i64>(rng()));
      tm[j] = static_cast<i64>(rng() % 20);
      bo[j] = rng() & 1;
      s[j] = words[rng() % 9];
    }
    Table t = mk({Column::from_f64("f", f), Column::from_i64("i1", i1), Column::from_i64("i2", i2), Column::from_time("tm", tm),
                  Column::from_bool("bo", bo), Column::from_text("s", s)});
    const char* colnames[] = {"f", "i1", "i2", "tm", "bo", "s"};
    for (int rep = 0; rep < 6; ++rep) {
      std::vector<SortKey> keys;
      const int nk = 1 + static_cast<int>(rng() % 3);
      const bool numeric_only = (rep % 2 == 0);
      for (int k = 0; k < nk; ++k) {
        const char* cn = colnames[rng() % (numeric_only ? 5 : 6)];
        keys.push_back({cn, (rng() & 1) != 0});
      }
      std::vector<i64> ref = iota_rows(n);
      std::stable_sort(ref.begin(), ref.end(), [&](i64 a, i64 b) {
        for (const SortKey& k : keys) { const int c = ref_cmp(t.at(k.column), k.desc, a, b); if (c) return c < 0; }
        return false;
      });
      const std::vector<i64> got = sort_order(t, keys);
      const bool same = got == ref;
      CHECK(same);
      if (!same) std::printf("    iter %d rep %d n=%lld first key %s desc=%d\n", iter, rep, static_cast<long long>(n), keys[0].column.c_str(), keys[0].desc);
    }
  }
}

// --- column operations -------------------------------------------------------------------------------------

TEST(with_select_drop_rename) {
  Table t = mk({Column::from_i64("a", {1, 2}), Column::from_text("b", {"x", "y"}), Column::from_f64("c", {0.5, 1.5})});
  Table w = with_columns(t, {Column::from_f64("c", {9, 8}), Column::from_i64("d", {7, 6})});
  CHECK(names(w) == (VS{"a", "b", "c", "d"}) && F(w.at("c")) == (VF{9, 8}) && I(w.at("d")) == (VI{7, 6}));
  CHECK(F(t.at("c")) == (VF{0.5, 1.5}));  // source untouched
  CHECK(w.at("a").data == t.at("a").data);  // unchanged columns shared
  CHECK(throws([&] { with_columns(t, {Column::from_i64("z", {1})}); }, "has 1 rows but table 't' has 2"));
  Table fresh = with_columns(Table{}, {Column::from_i64("z", {1, 2, 3})});
  CHECK(fresh.rows == 3);
  Table sel = select(t, {"c", "a"});
  CHECK(names(sel) == (VS{"c", "a"}) && sel.rows == 2);
  CHECK(select(t, {}).rows == 2 && select(t, {}).cols.empty());
  CHECK(throws([&] { select(t, {"a", "a"}); }, "listed twice"));
  CHECK(throws([&] { select(t, {"nope"}); }, "no column named 'nope'"));
  CHECK(names(drop(t, {"b"})) == (VS{"a", "c"}));
  CHECK(names(drop(t, {})) == (VS{"a", "b", "c"}));
  CHECK(throws([&] { drop(t, {"zz"}); }, "no column named 'zz'"));
  Table r = rename(t, {{"a", "id"}, {"c", "score"}});
  CHECK(names(r) == (VS{"id", "b", "score"}) && I(r.at("id")) == (VI{1, 2}));
  Table sw = rename(t, {{"a", "b"}, {"b", "a"}});  // swap
  CHECK(names(sw) == (VS{"b", "a", "c"}) && I(sw.at("b")) == (VI{1, 2}) && S(sw.at("a")) == (VS{"x", "y"}));
  CHECK(throws([&] { rename(t, {{"a", "c"}}); }, "two columns named 'c'"));
  CHECK(throws([&] { rename(t, {{"q", "r"}}); }, "no column named 'q'"));
  CHECK(names(t) == (VS{"a", "b", "c"}));
}

// --- grouping ----------------------------------------------------------------------------------------------

TEST(group_single_key_orders) {
  Table t = mk({Column::from_i64("k", {3, 1, 3, 2, 1, 3}), Column::from_i64("v", {10, 20, 30, 40, 50, 60})});
  Groups g = group_by(t, {"k"});
  CHECK(I(g.keys.at("k")) == (VI{1, 2, 3}));
  CHECK(g.rows == (std::vector<VI>{{1, 4}, {3}, {0, 2, 5}}));
  Groups f = group_by(t, {"k"}, GroupOrder::FirstSeen);
  CHECK(I(f.keys.at("k")) == (VI{3, 1, 2}));
  CHECK(f.rows == (std::vector<VI>{{0, 2, 5}, {1, 4}, {3}}));
  FlatGroups fl = group_flat(t, {"k"});
  CHECK(fl.count() == 3 && fl.offsets == (VI{0, 2, 3, 6}) && fl.rows == (VI{1, 4, 3, 0, 2, 5}));
  CHECK(fl.group(2).size() == 3 && fl.group(2)[1] == 2);
  CHECK(g.keys.rows == 3 && names(g.keys) == (VS{"k"}));
}

TEST(group_multi_key_text_unicode) {
  Table t = mk({Column::from_text("city", {"Z\xC3\xBCrich", "Oslo", "Z\xC3\xBCrich", "Oslo", "Z\xC3\xBCrich", "\xE6\x97\xA5\xE6\x9C\xAC"}),
                Column::from_i64("year", {2020, 2020, 2021, 2020, 2020, 2020})});
  Groups g = group_by(t, {"city", "year"});
  CHECK(S(g.keys.at("city")) == (VS{"Oslo", "Z\xC3\xBCrich", "Z\xC3\xBCrich", "\xE6\x97\xA5\xE6\x9C\xAC"}));
  CHECK(I(g.keys.at("year")) == (VI{2020, 2020, 2021, 2020}));
  CHECK(g.rows == (std::vector<VI>{{1, 3}, {0, 4}, {2}, {5}}));
  Groups f = group_by(t, {"year", "city"}, GroupOrder::FirstSeen);
  CHECK(names(f.keys) == (VS{"year", "city"}));
  CHECK(f.rows == (std::vector<VI>{{0, 4}, {1, 3}, {2}, {5}}));
}

TEST(group_nan_negzero_bool_time_keys) {
  Table t = mk({Column::from_f64("k", {1.0, NaN, NaN, 1.0, -0.0, 0.0, -std::numeric_limits<double>::quiet_NaN()})});
  Groups g = group_by(t, {"k"});
  CHECK(g.keys.rows == 3);
  CHECK(eqf(F(g.keys.at("k")), VF{0, 1, NaN}));
  CHECK(g.rows == (std::vector<VI>{{4, 5}, {0, 3}, {1, 2, 6}}));
  Table b = mk({Column::from_bool("k", {1, 0, 1}), Column::from_time("tm", {5, 5, 5})});
  Groups gb = group_by(b, {"k"});
  CHECK(I(gb.keys.at("k")) == (VI{0, 1}) && gb.rows == (std::vector<VI>{{1}, {0, 2}}));
  Groups gt = group_by(b, {"tm", "k"});
  CHECK(gt.rows == (std::vector<VI>{{1}, {0, 2}}));
  Table e = mk({Column::from_i64("k", {1, 2}), Column::from_f64("x", {NaN, NaN})});
  CHECK(group_by(e, {"x"}).rows == (std::vector<VI>{{0, 1}}));
}

TEST(group_empty_and_no_keys) {
  Table e = mk({Column::from_i64("k", {}), Column::from_f64("v", {})});
  Groups g = group_by(e, {"k"});
  CHECK(g.rows.empty() && g.keys.rows == 0 && g.keys.cols.size() == 1);
  Groups none = group_by(e, {});
  CHECK(none.rows.size() == 1 && none.rows[0].empty() && none.keys.cols.empty() && none.keys.rows == 1);
  Table t = mk({Column::from_i64("k", {5, 6, 7})});
  CHECK(group_by(t, {}).rows == (std::vector<VI>{{0, 1, 2}}));
  Table one = mk({Column::from_i64("k", {5})});
  CHECK(group_by(one, {"k"}).rows == (std::vector<VI>{{0}}));
  CHECK(throws([&] { group_by(t, {"nope"}); }, "no column named 'nope'"));
  CHECK(throws([&] { group_by(t, {"k", "k"}); }, "listed twice"));
}

TEST(group_many_keys_hash_growth) {
  std::mt19937_64 rng(5);
  const i64 n = 200000;
  VI k(static_cast<std::size_t>(n));
  for (auto& x : k) x = static_cast<i64>(rng() % 70000) * 1000003;
  Table t = mk({Column::from_i64("k", k)});
  FlatGroups g = group_flat(t, {"k"}, GroupOrder::FirstSeen);
  std::map<i64, std::size_t> seen;
  bool ok = true;
  for (i64 gi = 0; gi < g.count(); ++gi) {
    const i64 key = g.keys.at("k").get_i64(gi);
    ok &= seen.emplace(key, g.group(gi).size()).second;  // each key once
    for (i64 r : g.group(gi)) ok &= k[static_cast<std::size_t>(r)] == key;
  }
  CHECK(ok);
  std::map<i64, std::size_t> cnt;
  for (i64 x : k) ++cnt[x];
  CHECK(cnt == seen);
  CHECK(static_cast<std::size_t>(g.count()) == cnt.size());
}

// --- aggregators -------------------------------------------------------------------------------------------

TEST(aggregators_basic_and_nan) {
  Column x = Column::from_f64("x", {1, 2, NaN, 4, 5});
  VI all = iota_rows(5);
  CHECK_NEAR(agg_sum(x, all), 12, 1e-15);
  CHECK_NEAR(agg_mean(x, all), 3, 1e-15);
  CHECK_NEAR(agg_min(x, all), 1, 0);
  CHECK_NEAR(agg_max(x, all), 5, 0);
  CHECK_NEAR(agg_count(x, all), 4, 0);
  CHECK_NEAR(agg_first(x, all), 1, 0);
  CHECK_NEAR(agg_last(x, all), 5, 0);
  CHECK_NEAR(agg_median(x, all), 3, 1e-15);
  CHECK_NEAR(agg_var(x, all), 10.0 / 3.0, 1e-14);
  CHECK_NEAR(agg_std(x, all), std::sqrt(10.0 / 3.0), 1e-14);
  CHECK_NEAR(agg_var(x, all, 0), 2.5, 1e-14);
  CHECK_NEAR(agg_nunique(x, all), 4, 0);
  CHECK_NEAR(agg_percentile(x, all, 0.25), 1.75, 1e-14);
  CHECK_NEAR(agg_percentile(x, all, 0), 1, 0);
  CHECK_NEAR(agg_percentile(x, all, 1), 5, 0);
  CHECK_NEAR(agg_median(Column::from_f64("y", {7, 1, 5}), VI{0, 1, 2}), 5, 0);
  CHECK_NEAR(agg_median(Column::from_f64("y", {4, 1, 3, 2}), VI{0, 1, 2, 3}), 2.5, 0);
  // positional first/last do not skip NaN
  CHECK_NAN(agg_first(x, VI{2, 3}));
  CHECK_NEAR(agg_last(x, VI{3, 2}), NaN, 0);
  // only NaN / empty / out-of-range rows
  CHECK_ABS(agg_sum(x, VI{2}), 0, 0);
  CHECK_NAN(agg_mean(x, VI{2}));
  CHECK_NAN(agg_min(x, VI{2}));
  CHECK_NAN(agg_max(x, VI{2}));
  CHECK_NAN(agg_median(x, VI{2}));
  CHECK_NAN(agg_var(x, VI{2}));
  CHECK_NEAR(agg_count(x, VI{2}), 0, 0);
  CHECK_ABS(agg_sum(x, VI{}), 0, 0);
  CHECK_NAN(agg_mean(x, VI{}));
  CHECK_NAN(agg_first(x, VI{}));
  CHECK_NAN(agg_last(x, VI{}));
  CHECK_NEAR(agg_nunique(x, VI{}), 0, 0);
  CHECK_ABS(agg_sum(x, VI{-1, 99, 0}), 1, 0);  // out-of-range rows are ignored
  CHECK_NAN(agg_var(x, VI{0}));                // one value: sample variance undefined
  CHECK_ABS(agg_var(x, VI{0}, 0), 0, 0);
  CHECK_NAN(agg_percentile(x, all, NaN));
}

TEST(aggregators_precision_and_infinities) {
  Column c = Column::from_f64("c", {1e16, 1, -1e16});
  CHECK_ABS(agg_sum(c, VI{0, 1, 2}), 1, 0);      // naive left-to-right summation gives 0
  Column d = Column::from_f64("d", {0.1, 0.2, 0.3, 0.4});
  CHECK_NEAR(agg_sum(d, VI{0, 1, 2, 3}), 1.0, 1e-16);
  Column i = Column::from_f64("i", {1, Inf});
  CHECK(agg_sum(i, VI{0, 1}) == Inf);
  Column j = Column::from_f64("j", {Inf, -Inf});
  CHECK_NAN(agg_sum(j, VI{0, 1}));
  CHECK(agg_max(i, VI{0, 1}) == Inf);
  Column big = Column::from_f64("b", {1e308, 1e308});
  CHECK(agg_sum(big, VI{0, 1}) == Inf);
  // mean of values near 1e9 stays accurate
  Column h = Column::from_f64("h", {1e9 + 0.1, 1e9 + 0.2, 1e9 + 0.3});
  CHECK_NEAR(agg_mean(h, VI{0, 1, 2}), 1e9 + 0.2, 1e-15);
  CHECK_NEAR(agg_std(h, VI{0, 1, 2}), 0.1, 1e-4);
}

TEST(aggregators_int_bool_text) {
  Column n = Column::from_i64("n", {5, -3, 9, 9});
  VI all = iota_rows(4);
  CHECK_NEAR(agg_sum(n, all), 20, 0);
  CHECK(agg_sum_i64(n, all) == 20);
  CHECK_NEAR(agg_nunique(n, all), 3, 0);
  CHECK_NEAR(agg_min(n, all), -3, 0);
  CHECK(agg_arg_max(n, all) == 2);   // first of the tied maxima
  CHECK(agg_arg_min(n, all) == 1);
  CHECK(agg_arg_min(n, VI{}) == -1);
  Column big = Column::from_i64("b", {INT64_MAX, 1});
  CHECK(throws([&] { agg_sum_i64(big, VI{0, 1}); }, "overflow"));
  CHECK(throws([&] { agg_sum_i64(Column::from_f64("f", {1}), VI{0}); }, "needs an int column"));
  Column b = Column::from_bool("b", {1, 0, 1, 1});
  CHECK(agg_sum_i64(b, all) == 3);
  CHECK_NEAR(agg_mean(b, all), 0.75, 0);
  Column s = Column::from_text("s", {"pear", "apple", "pear", "", "fig"});
  VI sall = iota_rows(5);
  CHECK_NEAR(agg_count(s, sall), 5, 0);
  CHECK_NEAR(agg_nunique(s, sall), 4, 0);
  CHECK(agg_arg_min(s, sall) == 3);   // "" is the smallest string
  CHECK(agg_arg_max(s, sall) == 0);
  CHECK(throws([&] { agg_sum(s, sall); }, "sum of text column 's'"));
  CHECK(throws([&] { agg_mean(s, sall); }, "mean of text column"));
  CHECK(throws([&] { agg_median(s, sall); }, "median of text column"));
  CHECK(throws([&] { agg_std(s, sall); }, "variance of text column"));
  Column tm = Column::from_time("t", {30, 10, 20});
  CHECK(agg_arg_min(tm, VI{0, 1, 2}) == 1);
}

TEST(aggregate_by_name) {
  Column x = Column::from_f64("x", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10});
  VI all = iota_rows(10);
  CHECK_NEAR(agg_by_name("sum", x, all), 55, 0);
  CHECK_NEAR(agg_by_name("total", x, all), 55, 0);
  CHECK_NEAR(agg_by_name("avg", x, all), 5.5, 1e-15);
  CHECK_NEAR(agg_by_name("average", x, all), 5.5, 1e-15);
  CHECK_NEAR(agg_by_name("stdev", x, all), std::sqrt(82.5 / 9.0), 1e-14);
  CHECK_NEAR(agg_by_name("variance", x, all), 82.5 / 9.0, 1e-14);
  CHECK_NEAR(agg_by_name("p90", x, all), 9.1, 1e-14);
  CHECK_NEAR(agg_by_name("p50", x, all), 5.5, 1e-14);
  CHECK_NEAR(agg_by_name("percentile", x, all, 0.1), 1.9, 1e-14);
  CHECK_NEAR(agg_by_name("count", x, all), 10, 0);
  CHECK_NEAR(agg_by_name("nunique", x, all), 10, 0);
  CHECK(throws([&] { agg_by_name("bogus", x, all); }, "unknown aggregate 'bogus'"));
  CHECK(throws([&] { agg_by_name("p101", x, all); }, "unknown aggregate"));
}

// --- summarize ---------------------------------------------------------------------------------------------

namespace {
Table trades() {
  return mk({Column::from_text("side", {"buy", "sell", "buy", "sell", "buy"}), Column::from_i64("qty", {1, 5, 3, 5, 3}),
             Column::from_f64("px", {10.0, NaN, 12.0, 14.0, NaN}), Column::from_time("tm", {500, 100, 300, 200, 400}),
             Column::from_bool("win", {1, 0, 1, 1, 0})});
}
}  // namespace

TEST(summarize_builtin_by_side) {
  Table t = trades();
  Table s = summarize_builtin(t, {"side"},
                              {{"n", "count", ""}, {"tot", "sum", "qty"}, {"avgpx", "mean", "px"}, {"firstpx", "first", "px"}, {"lastq", "last", "qty"},
                               {"maxq", "max", "qty"}, {"minside", "min", "side"}, {"lasttm", "max", "tm"}, {"npx", "count", "px"},
                               {"wins", "sum", "win"}, {"medq", "median", "qty"}, {"sdq", "std", "qty"}, {"nu", "nunique", "qty"}});
  CHECK(s.rows == 2);
  CHECK(names(s) == (VS{"side", "n", "tot", "avgpx", "firstpx", "lastq", "maxq", "minside", "lasttm", "npx", "wins", "medq", "sdq", "nu"}));
  CHECK(dtypes(s) == (std::vector<Dtype>{Dtype::Text, Dtype::I64, Dtype::I64, Dtype::F64, Dtype::F64, Dtype::I64, Dtype::I64, Dtype::Text,
                                         Dtype::Time, Dtype::I64, Dtype::I64, Dtype::F64, Dtype::F64, Dtype::I64}));
  CHECK(S(s.at("side")) == (VS{"buy", "sell"}));
  CHECK(I(s.at("n")) == (VI{3, 2}));
  CHECK(I(s.at("tot")) == (VI{7, 10}));
  CHECK(eqf(F(s.at("avgpx")), VF{11, 14}));
  CHECK(eqf(F(s.at("firstpx")), VF{10, NaN}));   // positional: sell's first row has NaN
  CHECK(I(s.at("lastq")) == (VI{3, 5}));
  CHECK(I(s.at("maxq")) == (VI{3, 5}));
  CHECK(S(s.at("minside")) == (VS{"buy", "sell"}));
  CHECK(I(s.at("lasttm")) == (VI{500, 200}));
  CHECK(I(s.at("npx")) == (VI{2, 1}));
  CHECK(I(s.at("wins")) == (VI{2, 1}));
  CHECK(eqf(F(s.at("medq")), VF{3, 5}));
  CHECK_NEAR(F(s.at("sdq"))[0], std::sqrt(((1 - 7.0 / 3) * (1 - 7.0 / 3) + 2 * (3 - 7.0 / 3) * (3 - 7.0 / 3)) / 2), 1e-14);
  CHECK(std::isnan(F(s.at("sdq"))[1]) == false && F(s.at("sdq"))[1] == 0);
  CHECK(I(s.at("nu")) == (VI{2, 1}));
  // first-seen order
  Table f = summarize_builtin(t, {"side"}, {{"n", "count", ""}}, GroupOrder::FirstSeen);
  CHECK(S(f.at("side")) == (VS{"buy", "sell"}));
  Table r = summarize_builtin(mk({Column::from_text("side", {"z", "a", "z"})}), {"side"}, {{"n", "count", ""}}, GroupOrder::FirstSeen);
  CHECK(S(r.at("side")) == (VS{"z", "a"}) && I(r.at("n")) == (VI{2, 1}));
}

TEST(summarize_builtin_no_keys_and_empty) {
  Table t = trades();
  Table s = summarize_builtin(t, {}, {{"n", "count", ""}, {"total", "sum", "qty"}, {"hi", "max", "px"}, {"lo", "min", "px"}, {"p90q", "p90", "qty"}});
  CHECK(s.rows == 1 && names(s) == (VS{"n", "total", "hi", "lo", "p90q"}));
  CHECK(I(s.at("n")) == (VI{5}) && I(s.at("total")) == (VI{17}) && F(s.at("hi")) == (VF{14}) && F(s.at("lo")) == (VF{10}));
  CHECK_NEAR(F(s.at("p90q"))[0], 5.0, 1e-14);
  Table e = mk({Column::from_i64("q", {}), Column::from_f64("x", {}), Column::from_text("s", {})});
  Table se = summarize_builtin(e, {}, {{"n", "count", ""}, {"sq", "sum", "q"}, {"mx", "mean", "x"}, {"ms", "min", "s"}, {"fx", "first", "x"}});
  CHECK(se.rows == 1 && I(se.at("n")) == (VI{0}) && I(se.at("sq")) == (VI{0}) && std::isnan(F(se.at("mx"))[0]) && std::isnan(F(se.at("fx"))[0]));
  CHECK(S(se.at("ms")) == (VS{""}));
  Table sk = summarize_builtin(e, {"q"}, {{"n", "count", ""}, {"mx", "mean", "x"}});
  CHECK(sk.rows == 0 && names(sk) == (VS{"q", "n", "mx"}) && sk.at("n").dtype == Dtype::I64 && sk.at("mx").dtype == Dtype::F64);
  // group whose values are all NaN
  Table nn = mk({Column::from_i64("k", {1, 1}), Column::from_f64("x", {NaN, NaN}), Column::from_i64("i", {3, 4})});
  Table sn = summarize_builtin(nn, {"k"}, {{"mx", "max", "x"}, {"sm", "sum", "x"}, {"mn", "mean", "x"}, {"c", "count", "x"}});
  CHECK(std::isnan(F(sn.at("mx"))[0]) && F(sn.at("sm"))[0] == 0 && std::isnan(F(sn.at("mn"))[0]) && I(sn.at("c"))[0] == 0);
}

TEST(summarize_builtin_errors) {
  Table t = trades();
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"x", "bogus", "qty"}}); }, "unknown aggregate 'bogus'"));
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"x", "sum", "nope"}}); }, "no column named 'nope'"));
  CHECK(throws([&] { summarize_builtin(t, {"nope"}, {{"x", "count", ""}}); }, "no column named 'nope'"));
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"a", "count", ""}, {"a", "sum", "qty"}}); }, "defined twice"));
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"side", "count", ""}}); }, "defined twice"));
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"a", "sum", ""}}); }, "needs a column"));
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"a", "sum", "tm"}}); }, "cannot sum time"));
  CHECK(throws([&] { summarize_builtin(t, {"side"}, {{"a", "mean", "side"}}); }, "cannot take 'mean' of text"));
  Table big = mk({Column::from_i64("k", {1, 1}), Column::from_i64("v", {INT64_MAX, 1})});
  CHECK(throws([&] { summarize_builtin(big, {"k"}, {{"s", "sum", "v"}}); }, "overflow"));
  // arg field drives percentile
  Table p = mk({Column::from_f64("x", {1, 2, 3, 4, 5})});
  AggSpec spec{"q", "percentile", "x", 0.5};
  CHECK(F(summarize_builtin(p, {}, {spec}).at("q")) == (VF{3}));
}

// --- joins -------------------------------------------------------------------------------------------------

namespace {
Table join_left() {
  return mk({Column::from_i64("id", {1, 2, 2, 3, 4}), Column::from_text("lv", {"a", "b", "c", "d", "e"})});
}
Table join_right(bool extra) {
  VI id{2, 2, 3, 5};
  VF rv{10, 20, 30, 50};
  VS lv{"x", "y", "z", "w"};
  if (extra) { for (i64 v : {7, 8, 9}) { id.push_back(v); rv.push_back(static_cast<f64>(v) * 10); lv.push_back(std::string(1, static_cast<char>('p' + v - 7))); } }
  return mk({Column::from_i64("id", id), Column::from_f64("rv", rv), Column::from_text("lv", lv)});
}
}  // namespace

TEST(join_all_kinds_left_duplicates) {
  for (bool extra : {false, true}) {  // false: hash built on right; true: right is larger so the left side is built
    Table L = join_left(), R = join_right(extra);
    Table inner = join_tables(L, R, {"id"}, JoinKind::Inner);
    CHECK(names(inner) == (VS{"id", "lv", "rv", "lv_right"}));
    CHECK(I(inner.at("id")) == (VI{2, 2, 2, 2, 3}));
    CHECK(S(inner.at("lv")) == (VS{"b", "b", "c", "c", "d"}));
    CHECK(F(inner.at("rv")) == (VF{10, 20, 10, 20, 30}));
    CHECK(S(inner.at("lv_right")) == (VS{"x", "y", "x", "y", "z"}));

    Table left = join_tables(L, R, {"id"}, JoinKind::Left);
    CHECK(I(left.at("id")) == (VI{1, 2, 2, 2, 2, 3, 4}));
    CHECK(S(left.at("lv")) == (VS{"a", "b", "b", "c", "c", "d", "e"}));
    CHECK(eqf(F(left.at("rv")), VF{NaN, 10, 20, 10, 20, 30, NaN}));
    CHECK(S(left.at("lv_right")) == (VS{"", "x", "y", "x", "y", "z", ""}));

    Table right = join_tables(L, R, {"id"}, JoinKind::Right);
    VI rid{2, 2, 2, 2, 3, 5};
    VS rlv{"b", "b", "c", "c", "d", ""};
    VF rrv{10, 20, 10, 20, 30, 50};
    if (extra) { for (i64 v : {7, 8, 9}) { rid.push_back(v); rlv.push_back(""); rrv.push_back(static_cast<f64>(v) * 10); } }
    CHECK(I(right.at("id")) == rid);  // right-only rows carry the right key
    CHECK(S(right.at("lv")) == rlv);
    CHECK(F(right.at("rv")) == rrv);

    Table outer = join_tables(L, R, {"id"}, JoinKind::Outer);
    VI oid{1, 2, 2, 2, 2, 3, 4, 5};
    VS olv{"a", "b", "b", "c", "c", "d", "e", ""};
    VF orv{NaN, 10, 20, 10, 20, 30, NaN, 50};
    VS olr{"", "x", "y", "x", "y", "z", "", "w"};
    if (extra) { for (i64 v : {7, 8, 9}) { oid.push_back(v); olv.push_back(""); orv.push_back(static_cast<f64>(v) * 10); olr.push_back(std::string(1, static_cast<char>('p' + v - 7))); } }
    CHECK(I(outer.at("id")) == oid && S(outer.at("lv")) == olv && eqf(F(outer.at("rv")), orv) && S(outer.at("lv_right")) == olr);
    CHECK(outer.rows == static_cast<i64>(oid.size()));
  }
}

TEST(join_key_types_and_nulls) {
  // int key vs float key: exact equality, output key keeps the left dtype unless right-only rows widen it
  Table L = mk({Column::from_i64("id", {1, 2, 3}), Column::from_text("l", {"a", "b", "c"})});
  Table R = mk({Column::from_f64("id", {2.0, 3.5, 3.0, NaN}), Column::from_i64("r", {20, 35, 30, 99})});
  Table inner = join_tables(L, R, {"id"}, JoinKind::Inner);
  CHECK(I(inner.at("id")) == (VI{2, 3}) && inner.at("id").dtype == Dtype::I64 && I(inner.at("r")) == (VI{20, 30}));
  Table outer = join_tables(L, R, {"id"}, JoinKind::Outer);
  CHECK(outer.at("id").dtype == Dtype::F64 && eqf(F(outer.at("id")), VF{1, 2, 3, 3.5, NaN}));
  CHECK(I(outer.at("r")) == (VI{0, 20, 30, 35, 99}) && S(outer.at("l")) == (VS{"a", "b", "c", "", ""}));
  // large ints are not rounded into float equality
  Table A = mk({Column::from_i64("k", {9007199254740993LL, 9007199254740992LL})});
  Table B = mk({Column::from_f64("k", {9007199254740992.0}), Column::from_i64("v", {1})});
  Table AB = join_tables(A, B, {"k"}, JoinKind::Inner);
  CHECK(AB.rows == 1 && I(AB.at("k")) == (VI{9007199254740992LL}));
  // NaN keys never match each other; empty-string text keys do
  Table N1 = mk({Column::from_f64("k", {NaN, 1}), Column::from_i64("a", {1, 2})});
  Table N2 = mk({Column::from_f64("k", {NaN, 1}), Column::from_i64("b", {3, 4})});
  Table nj = join_tables(N1, N2, {"k"}, JoinKind::Inner);
  CHECK(nj.rows == 1 && I(nj.at("a")) == (VI{2}) && I(nj.at("b")) == (VI{4}));
  Table nl = join_tables(N1, N2, {"k"}, JoinKind::Left);
  CHECK(nl.rows == 2 && I(nl.at("b")) == (VI{0, 4}));
  Table T1 = mk({Column::from_text("k", {"", "\xC3\xA9", "x"}), Column::from_i64("a", {1, 2, 3})});
  Table T2 = mk({Column::from_text("k", {"\xC3\xA9", ""}), Column::from_i64("b", {10, 20})});
  Table tj = join_tables(T1, T2, {"k"}, JoinKind::Inner);
  CHECK(S(tj.at("k")) == (VS{"", "\xC3\xA9"}) && I(tj.at("b")) == (VI{20, 10}));
  // time keys, bool keys, two keys
  Table X = mk({Column::from_time("t", {5, 6, 7}), Column::from_text("s", {"a", "a", "b"}), Column::from_i64("x", {1, 2, 3})});
  Table Y = mk({Column::from_time("t", {6, 7, 7}), Column::from_text("s", {"a", "a", "b"}), Column::from_i64("y", {1, 2, 3})});
  Table xy = join_tables(X, Y, {"t", "s"}, JoinKind::Inner);
  CHECK(I(xy.at("t")) == (VI{6, 7}) && I(xy.at("x")) == (VI{2, 3}) && I(xy.at("y")) == (VI{1, 3}));
  CHECK(xy.at("t").dtype == Dtype::Time);
  Table bo1 = mk({Column::from_bool("b", {1, 0}), Column::from_i64("x", {1, 2})});
  Table bo2 = mk({Column::from_bool("b", {0}), Column::from_i64("y", {9})});
  CHECK(I(join_tables(bo1, bo2, {"b"}, JoinKind::Inner).at("x")) == (VI{2}));
}

TEST(join_fill_values_and_naming) {
  Table L = mk({Column::from_i64("id", {1, 2}), Column::from_i64("v", {10, 20}), Column::from_i64("v_right", {7, 8})});
  Table R = mk({Column::from_i64("id", {2}), Column::from_i64("v", {99}), Column::from_i64("i", {5}), Column::from_f64("f", {1.5}),
                Column::from_bool("b", {1}), Column::from_time("tm", {42}), Column::from_text("s", {"q"})});
  Table j = join_tables(L, R, {"id"}, JoinKind::Left);
  CHECK(names(j) == (VS{"id", "v", "v_right", "v_right_right", "i", "f", "b", "tm", "s"}));
  CHECK(I(j.at("v_right_right")) == (VI{0, 99}) && I(j.at("i")) == (VI{0, 5}) && eqf(F(j.at("f")), VF{NaN, 1.5}));
  CHECK(I(j.at("b")) == (VI{0, 1}) && I(j.at("tm")) == (VI{0, 42}) && S(j.at("s")) == (VS{"", "q"}));
  CHECK(dtypes(j) == (std::vector<Dtype>{Dtype::I64, Dtype::I64, Dtype::I64, Dtype::I64, Dtype::I64, Dtype::F64, Dtype::Bool, Dtype::Time, Dtype::Text}));
  // key column keeps its place in the left table
  Table L2 = mk({Column::from_text("name", {"a", "b"}), Column::from_i64("id", {1, 2})});
  Table R2 = mk({Column::from_i64("id", {2, 1}), Column::from_f64("w", {0.5, 1.5})});
  Table j2 = join_tables(L2, R2, {"id"}, JoinKind::Inner);
  CHECK(names(j2) == (VS{"name", "id", "w"}) && F(j2.at("w")) == (VF{1.5, 0.5}));
  // different key names: output uses the left name and drops the right key column
  Table R3 = mk({Column::from_i64("ident", {2}), Column::from_f64("w", {0.5})});
  Table j3 = join_tables(L2, R3, {"id"}, {"ident"}, JoinKind::Outer);
  CHECK(names(j3) == (VS{"name", "id", "w"}) && j3.rows == 2);
  Table R4 = mk({Column::from_i64("ident", {3}), Column::from_f64("w", {0.5})});
  Table j4 = join_tables(L2, R4, {"id"}, {"ident"}, JoinKind::Right);
  CHECK(I(j4.at("id")) == (VI{3}) && S(j4.at("name")) == (VS{""}));
}

TEST(join_errors_and_empty) {
  Table L = join_left(), R = join_right(false);
  CHECK(throws([&] { join_tables(L, R, {}, JoinKind::Inner); }, "at least one key"));
  CHECK(throws([&] { join_tables(L, R, {"nope"}, JoinKind::Inner); }, "left table 't' has no column 'nope'"));
  CHECK(throws([&] { join_tables(L, R, {"id"}, {"nope"}, JoinKind::Inner); }, "right table 't' has no column 'nope'"));
  CHECK(throws([&] { join_tables(L, R, {"lv"}, {"id"}, JoinKind::Inner); }, "'lv' is text in the left table but 'id' is int"));
  CHECK(throws([&] { join_tables(L, R, {"id", "id"}, JoinKind::Inner); }, "listed twice"));
  CHECK(throws([&] { join_tables(L, R, {"id"}, {"id", "rv"}, JoinKind::Inner); }, "same number"));
  Table Tm = mk({Column::from_time("id", {1})});
  CHECK(throws([&] { join_tables(L, Tm, {"id"}, JoinKind::Inner); }, "time in the right table"));
  Table EL = mk({Column::from_i64("id", {}), Column::from_text("lv", {})});
  Table ER = mk({Column::from_i64("id", {}), Column::from_f64("rv", {})});
  CHECK(join_tables(EL, ER, {"id"}, JoinKind::Outer).rows == 0);
  CHECK(join_tables(EL, ER, {"id"}, JoinKind::Outer).cols.size() == 3);
  Table jl = join_tables(L, ER, {"id"}, JoinKind::Left);
  CHECK(jl.rows == 5 && eqf(F(jl.at("rv")), VF{NaN, NaN, NaN, NaN, NaN}));
  CHECK(join_tables(L, ER, {"id"}, JoinKind::Inner).rows == 0);
  Table jr = join_tables(EL, R, {"id"}, JoinKind::Right);
  CHECK(jr.rows == 4 && I(jr.at("id")) == (VI{2, 2, 3, 5}) && S(jr.at("lv")) == (VS{"", "", "", ""}) && S(jr.at("lv_right")) == (VS{"x", "y", "z", "w"}));
  Table jo = join_tables(EL, R, {"id"}, JoinKind::Outer);
  CHECK(jo.rows == 4 && I(jo.at("id")) == (VI{2, 2, 3, 5}));
  CHECK(join_tables(EL, R, {"id"}, JoinKind::Left).rows == 0);
}

namespace {
struct RefPair { i64 a, b; };
// Reference join over int-or-NaN keys: nested loops, left order, unmatched right appended.
std::vector<RefPair> ref_join(const std::vector<f64>& ka, const std::vector<f64>& kb, JoinKind kind) {
  std::vector<RefPair> out;
  const bool kl = kind == JoinKind::Left || kind == JoinKind::Outer, kr = kind == JoinKind::Right || kind == JoinKind::Outer;
  std::vector<char> bhit(kb.size(), 0);
  for (std::size_t i = 0; i < ka.size(); ++i) {
    bool m = false;
    for (std::size_t j = 0; j < kb.size(); ++j)
      if (ka[i] == kb[j]) { out.push_back({static_cast<i64>(i), static_cast<i64>(j)}); m = true; bhit[j] = 1; }  // NaN == NaN is false
    if (!m && kl) out.push_back({static_cast<i64>(i), -1});
  }
  if (kr) for (std::size_t j = 0; j < kb.size(); ++j) if (!bhit[j]) out.push_back({-1, static_cast<i64>(j)});
  return out;
}
}  // namespace

TEST(join_random_cross_check) {
  std::mt19937_64 rng(99);
  const JoinKind kinds[] = {JoinKind::Inner, JoinKind::Left, JoinKind::Right, JoinKind::Outer};
  for (int iter = 0; iter < 400; ++iter) {
    const i64 na = static_cast<i64>(rng() % 40), nb = static_cast<i64>(rng() % 40);
    const int domain = 1 + static_cast<int>(rng() % 8);
    const int mode = iter % 3;  // 0: int/int, 1: float(with NaN)/float, 2: int/float
    VI ia, ib;
    VF fa, fb;
    for (i64 i = 0; i < na; ++i) { ia.push_back(static_cast<i64>(rng() % static_cast<unsigned>(domain))); fa.push_back(rng() % 6 == 0 ? NaN : static_cast<f64>(rng() % static_cast<unsigned>(domain))); }
    for (i64 i = 0; i < nb; ++i) { ib.push_back(static_cast<i64>(rng() % static_cast<unsigned>(domain))); fb.push_back(rng() % 6 == 0 ? NaN : static_cast<f64>(rng() % static_cast<unsigned>(domain))); }
    VI lv, rv;
    for (i64 i = 0; i < na; ++i) lv.push_back(1000 + i);
    for (i64 i = 0; i < nb; ++i) rv.push_back(2000 + i);
    Column ka = (mode == 1) ? Column::from_f64("k", fa) : Column::from_i64("k", ia);
    Column kb = (mode == 0) ? Column::from_i64("k", ib) : Column::from_f64("k", fb);
    Table L = mk({ka, Column::from_i64("lv", lv)});
    Table R = mk({kb, Column::from_i64("rv", rv)});
    VF refa = F(ka), refb = F(kb);
    for (JoinKind kind : kinds) {
      const auto pairs = ref_join(refa, refb, kind);
      Table j = join_tables(L, R, {"k"}, kind);
      bool ok = j.rows == static_cast<i64>(pairs.size());
      for (std::size_t p = 0; ok && p < pairs.size(); ++p) {
        const i64 a = pairs[p].a, b = pairs[p].b;
        const f64 key = a >= 0 ? refa[static_cast<std::size_t>(a)] : refb[static_cast<std::size_t>(b)];
        ok &= (j.at("k").get_f64(static_cast<i64>(p)) == key) || (std::isnan(key) && std::isnan(j.at("k").get_f64(static_cast<i64>(p))));
        ok &= j.at("lv").get_i64(static_cast<i64>(p)) == (a >= 0 ? 1000 + a : 0);
        ok &= j.at("rv").get_i64(static_cast<i64>(p)) == (b >= 0 ? 2000 + b : 0);
      }
      CHECK(ok);
      if (!ok) std::printf("    iter %d kind %d na=%lld nb=%lld mode=%d\n", iter, static_cast<int>(kind), static_cast<long long>(na), static_cast<long long>(nb), mode);
    }
  }
}

TEST(join_text_random_cross_check) {
  std::mt19937_64 rng(7);
  static const char* words[] = {"", "a", "b", "\xC3\xA9", "a longer key", "a longer key!", "zz"};
  for (int iter = 0; iter < 200; ++iter) {
    const i64 na = static_cast<i64>(rng() % 30), nb = static_cast<i64>(rng() % 30);
    VS sa, sb;
    VI lv, rv;
    for (i64 i = 0; i < na; ++i) { sa.push_back(words[rng() % 7]); lv.push_back(i); }
    for (i64 i = 0; i < nb; ++i) { sb.push_back(words[rng() % 7]); rv.push_back(i); }
    Table L = mk({Column::from_text("k", sa), Column::from_i64("lv", lv)});
    Table R = mk({Column::from_text("k", sb), Column::from_i64("rv", rv)});
    Table j = join_tables(L, R, {"k"}, JoinKind::Outer);
    std::vector<std::pair<i64, i64>> ref;
    std::vector<char> bhit(static_cast<std::size_t>(nb), 0);
    for (i64 i = 0; i < na; ++i) {
      bool m = false;
      for (i64 q = 0; q < nb; ++q) if (sa[static_cast<std::size_t>(i)] == sb[static_cast<std::size_t>(q)]) { ref.push_back({i, q}); m = true; bhit[static_cast<std::size_t>(q)] = 1; }
      if (!m) ref.push_back({i, -1});
    }
    for (i64 q = 0; q < nb; ++q) if (!bhit[static_cast<std::size_t>(q)]) ref.push_back({-1, q});
    bool ok = j.rows == static_cast<i64>(ref.size());
    for (std::size_t p = 0; ok && p < ref.size(); ++p) {
      const auto [a, b] = ref[p];
      ok &= j.at("k").get_text(static_cast<i64>(p)) == (a >= 0 ? sa[static_cast<std::size_t>(a)] : sb[static_cast<std::size_t>(b)]);
      ok &= j.at("lv").get_i64(static_cast<i64>(p)) == (a >= 0 ? a : 0);
      ok &= j.at("rv").get_i64(static_cast<i64>(p)) == (b >= 0 ? b : 0);
    }
    CHECK(ok);
  }
}

// --- stack -------------------------------------------------------------------------------------------------

TEST(stack_widening_and_errors) {
  Table A = mk({Column::from_i64("x", {1, 2}), Column::from_text("y", {"a", "b"})});
  Table B = mk({Column::from_text("y", {"c"}), Column::from_f64("x", {2.5})});
  Table s = stack_tables(A, B);
  CHECK(names(s) == (VS{"x", "y"}) && s.rows == 3);
  CHECK(s.at("x").dtype == Dtype::F64 && F(s.at("x")) == (VF{1, 2, 2.5}) && S(s.at("y")) == (VS{"a", "b", "c"}));
  CHECK(s.at("x").data != A.at("x").data);  // owned result
  Table C = mk({Column::from_i64("x", {9})});
  CHECK(throws([&] { stack_tables(A, C); }, "column 'y' is missing from table 't'"));
  CHECK(throws([&] { stack_tables(C, A); }, "column 'y' of table 't' is missing"));
  Table D = mk({Column::from_text("x", {"q"}), Column::from_text("y", {"c"})});
  CHECK(throws([&] { stack_tables(A, D); }, "column 'x' is int in one table but text in another"));
  Table E = mk({Column::from_time("x", {1}), Column::from_text("y", {"c"})});
  CHECK(throws([&] { stack_tables(A, E); }, "stack:"));
  // int32 + int64 -> int64; bool + bool; time + time; zero-row tables keep their columns
  Table P = mk({Column::owned_fixed<std::int32_t>("a", Dtype::I32, {1}), Column::from_bool("b", {1}), Column::from_time("t", {5})});
  Table Q = mk({Column::from_i64("a", {1LL << 40}), Column::from_bool("b", {0}), Column::from_time("t", {6})});
  Table pq = stack_tables(P, Q);
  CHECK(pq.at("a").dtype == Dtype::I64 && I(pq.at("a")) == (VI{1, 1LL << 40}) && pq.at("b").dtype == Dtype::Bool && I(pq.at("b")) == (VI{1, 0}));
  CHECK(pq.at("t").dtype == Dtype::Time && I(pq.at("t")) == (VI{5, 6}));
  Table Z = mk({Column::from_i64("x", {}), Column::from_text("y", {})});
  Table az = stack_tables(A, Z), za = stack_tables(Z, A);
  CHECK(az.rows == 2 && I(az.at("x")) == (VI{1, 2}) && S(za.at("y")) == (VS{"a", "b"}) && za.at("x").dtype == Dtype::I64);
  CHECK(stack_tables(Z, Z).rows == 0);
  Table a1 = mk({Column::from_i64("x", {1})}), a2 = mk({Column::from_i64("x", {2})}), a3 = mk({Column::from_i64("x", {3})});
  CHECK(I(stack_all({&a1, &a2, &a3}).at("x")) == (VI{1, 2, 3}));
  CHECK(throws([] { stack_all({}); }, "at least one table"));
  // stacking views of text columns
  Table big = mk({Column::from_text("s", {"p", "q", "r", "s"})});
  CHECK(S(stack_tables(tail(big, 2), head(big, 2)).at("s")) == (VS{"r", "s", "p", "q"}));
}

// --- describe / uniques / sampling / reshaping -----------------------------------------------------------

TEST(describe_values) {
  Table t = mk({Column::from_f64("x", {1, 2, 3, 4, NaN}), Column::from_i64("n", {10, 20, 30, 40, 50}), Column::from_text("s", {"a", "b", "a", "", "c"}),
                Column::from_bool("b", {1, 0, 1, 1, 0}), Column::from_time("tm", {1, 2, 3, 3, 3})});
  Table d = describe(t);
  CHECK(S(d.at("stat")) == (VS{"count", "mean", "std", "min", "25%", "50%", "75%", "max", "nunique", "nulls"}));
  CHECK(names(d) == (VS{"stat", "x", "n", "s", "b", "tm"}) && d.rows == 10);
  CHECK(nearf(F(d.at("x")), VF{4, 2.5, 1.2909944487358056, 1, 1.75, 2.5, 3.25, 4, 4, 1}, 1e-13));
  CHECK(nearf(F(d.at("n")), VF{5, 30, 15.811388300841896, 10, 20, 30, 40, 50, 5, 0}, 1e-13));
  CHECK(eqf(F(d.at("s")), VF{4, NaN, NaN, NaN, NaN, NaN, NaN, NaN, 3, 1}));
  CHECK(nearf(F(d.at("b")), VF{5, 0.6, 0.5477225575051661, 0, 0, 1, 1, 1, 2, 0}, 1e-13));
  CHECK(eqf(F(d.at("tm")), VF{5, NaN, NaN, NaN, NaN, NaN, NaN, NaN, 3, 0}));
  Table e = describe(mk({Column::from_f64("x", {}), Column::from_text("s", {})}));
  CHECK(eqf(F(e.at("x")), VF{0, NaN, NaN, NaN, NaN, NaN, NaN, NaN, 0, 0}) && eqf(F(e.at("s")), VF{0, NaN, NaN, NaN, NaN, NaN, NaN, NaN, 0, 0}));
  Table one = describe(mk({Column::from_f64("x", {7})}));
  CHECK(eqf(F(one.at("x")), VF{1, 7, NaN, 7, 7, 7, 7, 7, 1, 0}));
  Table clash = describe(mk({Column::from_f64("stat", {1})}));
  CHECK(names(clash) == (VS{"stat", "stat_"}));
}

TEST(unique_distinct_value_counts) {
  Column f = Column::from_f64("f", {3, 1, 3, NaN, 1, NaN, -0.0, 0.0});
  Column u = unique_values(f);
  CHECK(eqf(F(u), VF{3, 1, NaN, 0}) && u.name == "f");
  CHECK(S(unique_values(Column::from_text("s", {"b", "a", "b", "", "a", ""}))) == (VS{"b", "a", ""}));
  CHECK(unique_values(Column::from_i64("i", {})).rows == 0);
  Table t = mk({Column::from_i64("a", {1, 1, 2, 1}), Column::from_text("b", {"x", "x", "x", "y"})});
  Table d = distinct(t);
  CHECK(I(d.at("a")) == (VI{1, 2, 1}) && S(d.at("b")) == (VS{"x", "x", "y"}));
  Table all_distinct = mk({Column::from_i64("a", {1, 2, 3})});
  CHECK(distinct(all_distinct).at("a").data == all_distinct.at("a").data);  // identity run -> view
  Table vc = value_counts(Column::from_text("s", {"b", "a", "b", "c", "a", "b"}));
  CHECK(names(vc) == (VS{"value", "count"}) && S(vc.at("value")) == (VS{"b", "a", "c"}) && I(vc.at("count")) == (VI{3, 2, 1}));
  Table tie = value_counts(Column::from_i64("n", {5, 7, 5, 7, 9}));
  CHECK(I(tie.at("value")) == (VI{5, 7, 9}) && I(tie.at("count")) == (VI{2, 2, 1}));
  Table vcn = value_counts(Column::from_f64("f", {NaN, 1, NaN}));
  CHECK(eqf(F(vcn.at("value")), VF{NaN, 1}) && I(vcn.at("count")) == (VI{2, 1}));
  CHECK(value_counts(Column::from_i64("n", {})).rows == 0);
}

TEST(sample_rows_properties) {
  VI v = iota_rows(1000);
  Table t = mk({Column::from_i64("i", v)});
  Table a = sample_rows(t, 100, 42), b = sample_rows(t, 100, 42), c = sample_rows(t, 100, 43);
  CHECK(a.rows == 100 && I(a.at("i")) == I(b.at("i")) && I(a.at("i")) != I(c.at("i")));
  VI av = I(a.at("i"));
  CHECK(std::is_sorted(av.begin(), av.end()) && std::adjacent_find(av.begin(), av.end()) == av.end());  // ascending, distinct
  CHECK(sample_rows(t, 5000, 1).rows == 1000 && I(sample_rows(t, 5000, 1).at("i")) == v);
  CHECK(sample_rows(t, 0, 1).rows == 0 && sample_rows(t, 1000, 9).rows == 1000);
  CHECK(throws([&] { sample_rows(t, -1, 1); }, "cannot be negative"));
  CHECK(sample_rows(mk({Column::from_i64("i", {})}), 3, 1).rows == 0);
  double mean_idx = 0;
  const int trials = 200;
  for (int s = 0; s < trials; ++s) { VI x = I(sample_rows(t, 10, static_cast<std::uint64_t>(s)).at("i")); mean_idx += std::accumulate(x.begin(), x.end(), 0.0) / 10.0; }
  mean_idx /= trials;
  CHECK(mean_idx > 450 && mean_idx < 550);  // unbiased over the whole range
  // every exact count, many seeds
  bool exact = true;
  for (int s = 0; s < 300; ++s) exact &= sample_rows(t, 37, static_cast<std::uint64_t>(s) * 7919).rows == 37;
  CHECK(exact);
}

TEST(pivot_and_melt) {
  Table t = mk({Column::from_text("region", {"N", "S", "N", "S", "N", "W"}), Column::from_i64("q", {1, 1, 2, 2, 1, 1}),
                Column::from_f64("sales", {10, 20, 30, 40, 5, 7})});
  Table p = pivot(t, "region", "q", "sales", "sum");
  CHECK(names(p) == (VS{"region", "1", "2"}) && S(p.at("region")) == (VS{"N", "S", "W"}));
  CHECK(eqf(F(p.at("1")), VF{15, 20, 7}) && eqf(F(p.at("2")), VF{30, 40, NaN}));
  Table pc = pivot(t, "region", "q", "sales", "count");
  CHECK(F(pc.at("1")) == (VF{2, 1, 1}) && F(pc.at("2")) == (VF{1, 1, 0}));
  Table pm = pivot(t, "region", "q", "sales", "mean");
  CHECK(eqf(F(pm.at("1")), VF{7.5, 20, 7}));
  Table pt = pivot(t, "q", "region", "sales", "max");
  CHECK(names(pt) == (VS{"q", "N", "S", "W"}) && eqf(F(pt.at("N")), VF{10, 30}) && eqf(F(pt.at("W")), VF{7, NaN}));
  Table pn = pivot(t, std::vector<std::string>{"region", "q"}, "q", "sales", "sum");  // several index columns
  CHECK(pn.cols.size() == 4 && names(pn)[2] == "1" && names(pn)[3] == "2");
  Table cl = mk({Column::from_i64("1", {1, 1}), Column::from_i64("c", {1, 2}), Column::from_i64("v", {5, 6})});
  CHECK(names(pivot(cl, "1", "c", "v")) == (VS{"1", "1_", "2"}));
  CHECK(throws([&] { pivot(t, std::vector<std::string>{}, "q", "sales"); }, "at least one index"));
  CHECK(throws([&] { pivot(t, "region", "q", "sales", "bogus"); }, "unknown aggregate"));

  Table w = mk({Column::from_i64("id", {1, 2}), Column::from_f64("a", {1.5, 2.5}), Column::from_i64("b", {3, 4})});
  Table m = melt(w, {"id"});
  CHECK(names(m) == (VS{"id", "variable", "value"}) && m.rows == 4);
  CHECK(I(m.at("id")) == (VI{1, 2, 1, 2}) && S(m.at("variable")) == (VS{"a", "a", "b", "b"}) && m.at("value").dtype == Dtype::F64 && F(m.at("value")) == (VF{1.5, 2.5, 3, 4}));
  Table mix = mk({Column::from_i64("id", {1}), Column::from_text("s", {"x"}), Column::from_i64("n", {7}), Column::from_bool("b", {1})});
  Table mm = melt(mix, {"id"}, {"s", "n", "b"}, "field", "val");
  CHECK(names(mm) == (VS{"id", "field", "val"}) && mm.at("val").dtype == Dtype::Text && S(mm.at("val")) == (VS{"x", "7", "true"}));
  Table mi = melt(mk({Column::from_i64("a", {1, 2}), Column::from_i64("b", {3, 4})}), {});
  CHECK(mi.at("value").dtype == Dtype::I64 && I(mi.at("value")) == (VI{1, 2, 3, 4}) && names(mi) == (VS{"variable", "value"}));
  CHECK(throws([&] { melt(w, {"nope"}); }, "no column named 'nope'"));
  CHECK(throws([&] { melt(w, {"id"}, {"zz"}); }, "no column named 'zz'"));
  CHECK(throws([&] { melt(w, {"id", "a", "b"}); }, "no value columns"));
  CHECK(throws([&] { melt(w, {"id"}, {}, "id", "value"); }, "clash"));
}

TEST(fill_and_drop_missing) {
  Table t = mk({Column::from_f64("x", {NaN, 1, NaN, 3, NaN}), Column::from_text("s", {"", "a", "", "b", ""}), Column::from_i64("n", {1, 2, 3, 4, 5})});
  CHECK(eqf(F(fill_missing(t, "x", 0.0).at("x")), VF{0, 1, 0, 3, 0}));
  CHECK(eqf(F(fill_missing(t, "x", FillMethod::Forward).at("x")), VF{NaN, 1, 1, 3, 3}));
  CHECK(eqf(F(fill_missing(t, "x", FillMethod::Backward).at("x")), VF{1, 1, 3, 3, NaN}));
  CHECK(eqf(F(fill_missing(t, "x", FillMethod::Mean).at("x")), VF{2, 1, 2, 3, 2}));
  CHECK(eqf(F(fill_missing(t, "x", FillMethod::Median).at("x")), VF{2, 1, 2, 3, 2}));
  CHECK(S(fill_missing(t, "s", std::string("?")).at("s")) == (VS{"?", "a", "?", "b", "?"}));
  CHECK(S(fill_missing(t, "s", "n/a").at("s")) == (VS{"n/a", "a", "n/a", "b", "n/a"}));
  CHECK(S(fill_missing(t, "s", FillMethod::Forward).at("s")) == (VS{"", "a", "a", "b", "b"}));
  CHECK(S(fill_missing(t, "s", FillMethod::Backward).at("s")) == (VS{"a", "a", "b", "b", ""}));
  CHECK(fill_missing(t, "n", 5.0).at("n").data == t.at("n").data);  // no missing values possible: unchanged
  CHECK(fill_missing(t, "n", FillMethod::Mean).at("n").data == t.at("n").data);
  CHECK(eqf(F(t.at("x")), VF{NaN, 1, NaN, 3, NaN}));  // source untouched
  CHECK(throws([&] { fill_missing(t, "s", 1.0); }, "is text"));
  CHECK(throws([&] { fill_missing(t, "x", std::string("a")); }, "is float"));
  CHECK(throws([&] { fill_missing(t, "s", FillMethod::Mean); }, "mean or median"));
  CHECK(throws([&] { fill_missing(t, "zz", 1.0); }, "no column named 'zz'"));
  Table f32 = mk({Column::owned_fixed<float>("f", Dtype::F32, {std::numeric_limits<float>::quiet_NaN(), 2.f})});
  Table f32f = fill_missing(f32, "f", 9.0);
  CHECK(f32f.at("f").dtype == Dtype::F32 && F(f32f.at("f")) == (VF{9, 2}));
  Table allnan = mk({Column::from_f64("x", {NaN, NaN})});
  CHECK(eqf(F(fill_missing(allnan, "x", FillMethod::Mean).at("x")), VF{NaN, NaN}));

  Table u = mk({Column::from_f64("x", {NaN, 1, 2, NaN, 4}), Column::from_text("s", {"a", "", "c", "d", "e"}), Column::from_i64("n", {1, 2, 3, 4, 5})});
  CHECK(I(drop_missing(u).at("n")) == (VI{3, 5}));
  CHECK(I(drop_missing(u, {"x"}).at("n")) == (VI{2, 3, 5}));
  CHECK(I(drop_missing(u, {"s"}).at("n")) == (VI{1, 3, 4, 5}));
  CHECK(I(drop_missing(u, {"x", "s"}).at("n")) == (VI{3, 5}));
  CHECK(drop_missing(u, {"n"}).rows == 5);
  CHECK(drop_missing(mk({Column::from_i64("a", {})})).rows == 0);
  CHECK(throws([&] { drop_missing(u, {"zz"}); }, "no column named"));
}

// --- group_by vs reference ---------------------------------------------------------------------------------

TEST(group_summarize_random_cross_check) {
  std::mt19937_64 rng(31337);
  for (int iter = 0; iter < 60; ++iter) {
    const i64 n = static_cast<i64>(rng() % 500);
    const int dom = 1 + static_cast<int>(rng() % 12);
    VS city(static_cast<std::size_t>(n));
    VI yr(static_cast<std::size_t>(n)), q(static_cast<std::size_t>(n));
    VF px(static_cast<std::size_t>(n));
    static const char* cs[] = {"Oslo", "Z\xC3\xBCrich", "\xE6\x97\xA5\xE6\x9C\xAC", "", "Rome", "Lima"};
    for (i64 i = 0; i < n; ++i) {
      const std::size_t k = static_cast<std::size_t>(i);
      city[k] = cs[rng() % static_cast<unsigned>(std::min(dom, 6))];
      yr[k] = 2000 + static_cast<i64>(rng() % static_cast<unsigned>(std::min(dom, 3)));
      q[k] = static_cast<i64>(rng() % 100) - 50;
      px[k] = rng() % 5 == 0 ? NaN : static_cast<f64>(rng() % 1000) / 8.0;
    }
    Table t = mk({Column::from_text("city", city), Column::from_i64("yr", yr), Column::from_i64("q", q), Column::from_f64("px", px)});
    std::map<std::pair<std::string, i64>, std::vector<i64>> ref;
    for (i64 i = 0; i < n; ++i) ref[{city[static_cast<std::size_t>(i)], yr[static_cast<std::size_t>(i)]}].push_back(i);
    Table s = summarize_builtin(t, {"city", "yr"}, {{"n", "count", ""}, {"sq", "sum", "q"}, {"mp", "mean", "px"}, {"mx", "max", "px"}, {"cp", "count", "px"}});
    bool ok = s.rows == static_cast<i64>(ref.size());
    i64 gi = 0;
    for (const auto& [key, rows] : ref) {  // std::map order == byte order of text, then int: the Sorted order
      if (!ok) break;
      ok &= s.at("city").get_text(gi) == key.first && s.at("yr").get_i64(gi) == key.second;
      ok &= s.at("n").get_i64(gi) == static_cast<i64>(rows.size());
      i64 sq = 0;
      double sp = 0, mx = NaN;
      i64 cp = 0;
      for (i64 r : rows) { sq += q[static_cast<std::size_t>(r)]; const double x = px[static_cast<std::size_t>(r)]; if (!std::isnan(x)) { sp += x; ++cp; mx = std::isnan(mx) ? x : std::max(mx, x); } }
      ok &= s.at("sq").get_i64(gi) == sq;
      ok &= s.at("cp").get_i64(gi) == cp;
      const double want_mean = cp ? sp / static_cast<double>(cp) : NaN;
      ok &= scrub_test::near(s.at("mp").get_f64(gi), want_mean, 1e-12);
      ok &= (std::isnan(mx) && std::isnan(s.at("mx").get_f64(gi))) || s.at("mx").get_f64(gi) == mx;
      ++gi;
    }
    CHECK(ok);
    if (!ok) std::printf("    iter %d n=%lld\n", iter, static_cast<long long>(n));
  }
}

// =====================================================================================================
// 10M-row performance run
// =====================================================================================================

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#undef near  // windows.h defines these as empty macros; check.hpp uses scrub_test::near
#undef far
#endif

namespace {

double peak_mb() {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS pmc;
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc)) return static_cast<double>(pmc.PeakWorkingSetSize) / 1048576.0;
#endif
  return 0;
}

// Hard 4 GB cap for this process (job object); the run aborts instead of swapping if the runtime misbehaves.
void cap_memory_4gb() {
#ifdef _WIN32
  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (!job) return;
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
  info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
  info.ProcessMemoryLimit = static_cast<SIZE_T>(4ull << 30);
  if (SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof info)) AssignProcessToJobObject(job, GetCurrentProcess());
#endif
}

struct Timer {
  std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  double s() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }
};

void report(const char* what, const Timer& t) { std::printf("    %-52s %7.3f s   peak %7.0f MB\n", what, t.s(), peak_mb()); }

}  // namespace

TEST(perf_large_table) {
  const char* env = std::getenv("SCRUB_PERF_ROWS");
  const i64 N = env ? std::atoll(env) : 10'000'000;
  cap_memory_4gb();
  std::printf("    rows = %lld\n", static_cast<long long>(N));
  std::mt19937_64 rng(1);
  Timer gen;
  Table t;
  {
    VI ts(static_cast<std::size_t>(N)), key(static_cast<std::size_t>(N)), qty(static_cast<std::size_t>(N));
    VF px(static_cast<std::size_t>(N));
    for (i64 i = 0; i < N; ++i) {
      const std::size_t k = static_cast<std::size_t>(i);
      ts[k] = i * 1'000'000LL;
      key[k] = static_cast<i64>(rng() % 1000);
      px[k] = 4000.0 + static_cast<f64>(rng() % 2'000'000) / 1000.0;
      qty[k] = 1 + static_cast<i64>(rng() % 50);
    }
    t = mk({Column::from_time("ts", std::move(ts)), Column::from_i64("key", std::move(key)), Column::from_f64("px", std::move(px)), Column::from_i64("qty", std::move(qty))});
  }
  report("generate 4 columns", gen);
  const Column& px = t.at("px");

  {
    Timer tm;
    Table s = sort_by(t, "px");
    report("sort_by px (float, 1 key)", tm);
    bool ok = true;
    for (i64 i = 1; i < N && ok; i += 997) ok &= s.at("px").get_f64(i - 1) <= s.at("px").get_f64(i);
    ok &= s.at("px").get_f64(0) <= s.at("px").get_f64(N - 1);
    CHECK(ok);
  }
  {
    Timer tm;
    Table s = sort_by(t, std::vector<SortKey>{{"key", false}, {"px", true}});
    report("sort_by key asc, px desc (2 keys)", tm);
    bool ok = true;
    for (i64 i = 1; i < N && ok; ++i) {
      const i64 k0 = s.at("key").get_i64(i - 1), k1 = s.at("key").get_i64(i);
      ok &= k0 < k1 || (k0 == k1 && s.at("px").get_f64(i - 1) >= s.at("px").get_f64(i));
    }
    CHECK(ok);
  }
  {
    Timer tm;
    Table f = filter_rows(t, [&](i64 i) { return px.get_f64(i) > 5000.0; });
    report("filter px > 5000", tm);
    i64 want = 0;
    for (i64 i = 0; i < N; ++i) want += px.get_f64(i) > 5000.0;
    CHECK(f.rows == want);
  }
  {
    Timer tm;
    Table s = summarize_builtin(t, {"key"}, {{"n", "count", ""}, {"tot", "sum", "qty"}, {"avg", "mean", "px"}, {"hi", "max", "px"}, {"lo", "min", "px"}});
    report("summarize by key (1000 groups, 5 aggs)", tm);
    CHECK(s.rows == 1000);
    i64 total = 0, cnt = 0;
    for (i64 i = 0; i < s.rows; ++i) { total += s.at("tot").get_i64(i); cnt += s.at("n").get_i64(i); }
    i64 want = 0;
    for (i64 i = 0; i < N; ++i) want += t.at("qty").get_i64(i);
    CHECK(cnt == N && total == want);
  }
  {
    Timer tm;
    Table s = summarize_builtin(t, {"key", "qty"}, {{"n", "count", ""}, {"avg", "mean", "px"}});
    report("summarize by key, qty (50000 groups)", tm);
    CHECK(s.rows == 50000);
  }
  {
    Timer tm;
    FlatGroups g = group_flat(t, {"ts"}, GroupOrder::FirstSeen);
    report("group_flat by unique ts (all rows distinct)", tm);
    CHECK(g.count() == N);
  }
  {
    // dimension join: 1M-row right table, every left row matches exactly one
    const i64 D = 1'000'000;
    VI id(static_cast<std::size_t>(D));
    VF w(static_cast<std::size_t>(D));
    for (i64 i = 0; i < D; ++i) { id[static_cast<std::size_t>(i)] = i; w[static_cast<std::size_t>(i)] = static_cast<f64>(i) * 0.5; }
    Table dim = mk({Column::from_i64("k2", std::move(id)), Column::from_f64("w", std::move(w))});
    VI k2(static_cast<std::size_t>(N));
    for (auto& x : k2) x = static_cast<i64>(rng() % static_cast<unsigned>(D));
    Table left = with_columns(t, {Column::from_i64("k2", std::move(k2))});
    Timer tm;
    Table j = join_tables(left, dim, {"k2"}, JoinKind::Left);
    report("left join 10M x 1M dimension (build on right)", tm);
    bool ok = j.rows == N;
    for (i64 i = 0; i < N && ok; i += 4999) ok &= j.at("w").get_f64(i) == static_cast<f64>(j.at("k2").get_i64(i)) * 0.5;
    CHECK(ok);
    Timer tm2;
    Table j2 = join_tables(dim, left, {"k2"}, JoinKind::Inner);  // left (1M) smaller: build on left, counting sort back to left order
    report("inner join 1M x 10M (build on left)", tm2);
    CHECK(j2.rows == N);
    bool ordered = true;
    for (i64 i = 1; i < j2.rows && ordered; i += 1) ordered &= j2.at("k2").get_i64(i - 1) <= j2.at("k2").get_i64(i);
    CHECK(ordered);  // left order == ascending id
  }
  {
    // same-size join on a unique key, shuffled right side
    VI order = iota_rows(N);
    std::shuffle(order.begin(), order.end(), rng);
    VI rts(static_cast<std::size_t>(N));
    VF rv(static_cast<std::size_t>(N));
    for (i64 i = 0; i < N; ++i) { rts[static_cast<std::size_t>(i)] = order[static_cast<std::size_t>(i)] * 1'000'000LL; rv[static_cast<std::size_t>(i)] = static_cast<f64>(order[static_cast<std::size_t>(i)]); }
    order = VI();
    Table right = mk({Column::from_time("ts", std::move(rts)), Column::from_f64("rv", std::move(rv))});
    Timer tm;
    Table j = join_tables(t, right, {"ts"}, JoinKind::Inner);
    report("inner join 10M x 10M on unique time key", tm);
    bool ok = j.rows == N;
    for (i64 i = 0; i < N && ok; i += 9973) ok &= j.at("rv").get_f64(i) == static_cast<f64>(j.at("ts").get_i64(i) / 1'000'000LL);
    CHECK(ok);
  }
  {
    Timer tm;
    Table sorted = sort_by(t, "ts");  // already sorted: should come back as a view
    report("sort_by ts (already sorted)", tm);
    CHECK(sorted.at("ts").data == t.at("ts").data);
  }
  {
    Timer tm;
    Table d = describe(select(t, {"px"}));
    report("describe px", tm);
    CHECK(d.rows == 10 && F(d.at("px"))[0] == static_cast<f64>(N));
  }
  {
    Timer tm;
    Table s = stack_tables(head(t, N / 2), tail(t, N / 2));
    report("stack two halves", tm);
    CHECK(s.rows == N && s.at("ts").get_i64(N - 1) == t.at("ts").get_i64(N - 1));
  }
  {
    const i64 M = std::min<i64>(N, 2'000'000);
    VS words(static_cast<std::size_t>(M));
    for (i64 i = 0; i < M; ++i) words[static_cast<std::size_t>(i)] = "sym" + std::to_string(rng() % 100000) + (i % 7 == 0 ? "_x" : "");
    Table tw = mk({make_text_column("w", words), Column::from_f64("v", std::vector<f64>(static_cast<std::size_t>(M), 1.0))});
    Timer tm;
    Table s = sort_by(tw, "w");
    report("sort_by text (2M rows, ~200k distinct)", tm);
    bool ok = true;
    for (i64 i = 1; i < M && ok; ++i) ok &= s.at("w").get_text(i - 1) <= s.at("w").get_text(i);
    CHECK(ok);
    Timer tm2;
    Table g = summarize_builtin(tw, {"w"}, {{"n", "count", ""}, {"v", "sum", "v"}});
    report("summarize by text (2M rows)", tm2);
    i64 total = 0;
    for (i64 i = 0; i < g.rows; ++i) total += g.at("n").get_i64(i);
    CHECK(total == M);
    Timer tm3;
    const std::string path = (std::filesystem::temp_directory_path() / "scrub_perf.csv").string();
    write_csv(head(t, std::min<i64>(N, 1'000'000)), path);
    report("write_csv 1M rows x 4 cols", tm3);
    std::filesystem::remove(path);
    Timer tm4;
    std::string js = table_to_json(t, "t");
    CHECK(js.size() > 1000);
    std::string txt = table_to_text(t);
    report("table_to_json (1000 rows) + table_to_text", tm4);
  }
  std::printf("    final peak working set: %.0f MB\n", peak_mb());
  CHECK(peak_mb() < 4096);
}

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  return scrub_test::run_all();
}
