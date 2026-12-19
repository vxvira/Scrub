// scrub::Value: encoding round trips, conversions, errors, display, dynamic arithmetic.
#include <scrub/value.hpp>
#include <chrono>
#include <cstdio>
#include <cstring>
#include "check.hpp"
using namespace scrub;

#define THROWS(expr, sub)                                                                                        \
  do {                                                                                                           \
    ++scrub_test::checks();                                                                                      \
    bool threw_ = false;                                                                                         \
    try { (void)(expr); }                                                                                        \
    catch (const ValueError& e_) {                                                                               \
      threw_ = true;                                                                                             \
      if (std::string(e_.what()).find(sub) == std::string::npos) {                                               \
        ++scrub_test::failures();                                                                                \
        std::printf("  %s:%d message '%s' does not contain '%s'\n", __FILE__, __LINE__, e_.what(), sub);         \
      }                                                                                                          \
    }                                                                                                            \
    if (!threw_) { ++scrub_test::failures(); std::printf("  %s:%d no ValueError from %s\n", __FILE__, __LINE__, #expr); } \
  } while (0)

static std::string hex(const std::string& s) {
  std::string o;
  char b[4];
  for (unsigned char c : s) { std::snprintf(b, sizeof b, "%02x", c); o += b; }
  return o;
}
static std::string unhex(std::string_view h) {
  std::string o;
  int hi = -1;
  for (char c : h) {
    if (c == ' ') continue;
    int v = c <= '9' ? c - '0' : c - 'a' + 10;
    if (hi < 0) hi = v; else { o += static_cast<char>(hi * 16 + v); hi = -1; }
  }
  return o;
}
static Value rt(const Value& v) {
  std::string e = encode(v);
  CHECK(e.size() == encoded_size(v));
  return decode(e);
}
static void check_rt(const Value& v) {
  Value w = rt(v);
  ++scrub_test::checks();
  if (!identical(v, w)) {
    ++scrub_test::failures();
    std::printf("  round trip changed %s into %s\n", v.to_debug(8).c_str(), w.to_debug(8).c_str());
  }
}

TEST(golden_vectors_match_python) {
  CHECK(hex(encode(Value())) == "00");
  CHECK(hex(encode(Value(true))) == "0101");
  CHECK(hex(encode(Value(5))) == "020500000000000000");
  CHECK(hex(encode(Value(1.5))) == "03000000000000f83f");
  CHECK(hex(encode(Value("hi"))) == "04020000006869");
  CHECK(hex(encode(Value::list({Value(1), Value(true)}))) == "0500020000000201000000000000000101");
  CHECK(hex(encode(Value::tuple({Value(1)}))) == "05010100000002" "0100000000000000");
  CHECK(hex(encode(Value::record({{"a", Value()}}))) == "06010000000100000061" "00");
  CHECK(encode(Value(Value::F64Array{1.0})) == unhex("07 01000000 000000000000f03f"));
  CHECK(encode(Value(Value::I64Array{1, 2})) == unhex("08 02000000 0100000000000000 0200000000000000"));
  CHECK(encode(Value(Value::TextArray{"a", "bc"})) == unhex("09 02000000 03000000 01000000 02000000 616263"));
  CHECK(encode(Value(Value::BoolArray{1, 0, 1})) == unhex("0b 03000000 010001"));
  Table t;
  t.name = "t";
  t.add(Column::from_f64("x", {1.0, 2.0}));
  t.add(Column::from_text("s", {"a", "bc"}));
  const char* table_hex = "0a 01000000 74 02000000 02000000 01000000 78 01 000000000000f03f 0000000000000040 "
                          "01000000 73 04 03000000 01000000 02000000 616263";
  CHECK(encode(Value(t)) == unhex(table_hex));
  Value d = decode(unhex(table_hex));
  CHECK(d.is_table() && d.as_table().name == "t" && d.as_table().rows == 2);
  CHECK(d.as_table().at("s").get_text(1) == "bc" && d.as_table().at("x").get_f64(1) == 2.0);
  CHECK(identical(decode(unhex("05 00 02000000 02 0100000000000000 01 01")), Value::list({Value(1), Value(true)})));
}

TEST(roundtrip_scalars_and_containers) {
  check_rt(Value());
  check_rt(Value(true));
  check_rt(Value(false));
  check_rt(Value(0));
  check_rt(Value(-1));
  check_rt(Value(INT64_MAX));
  check_rt(Value(INT64_MIN));
  check_rt(Value(0.0));
  check_rt(Value(-0.0));
  check_rt(Value(1e308));
  check_rt(Value(5e-324));
  check_rt(Value(Inf));
  check_rt(Value(-Inf));
  check_rt(Value(NaN));
  check_rt(Value(""));
  check_rt(Value("plain"));
  check_rt(Value("h\xC3\xA9llo \xE4\xB8\x96\xE7\x95\x8C \xF0\x9F\x98\x80"));
  check_rt(Value(std::string("embedded\0nul", 12)));
  check_rt(Value(std::string(100000, 'x')));
  check_rt(Value::list());
  check_rt(Value::tuple({}));
  check_rt(Value::record());
  check_rt(Value::list({Value::list(), Value::record(), Value()}));
  check_rt(Value::record({{"z", 1}, {"a", Value::list({1, 2.5, "x"})}, {"", Value::tuple({Value(1), Value::tuple({Value(2)})})}}));
  check_rt(Value::record({{"deep", Value::record({{"deeper", Value::record({{"deepest", Value::list({Value::list({Value(1)})})}})}})}}));
  Value w = rt(Value::record({{"z", 1}, {"a", 2}, {"m", 3}}));
  CHECK((w.keys() == std::vector<std::string>{"z", "a", "m"}));  // order kept
  CHECK(rt(Value::tuple({Value(1)})).is_tuple());
  CHECK(!rt(Value::list({Value(1)})).is_tuple());
  // negative zero keeps its sign, nan keeps its payload bits
  CHECK(std::signbit(rt(Value(-0.0)).as_float()));
  std::uint64_t bits = 0x7FF8000000001234ull, out;
  double nanp;
  std::memcpy(&nanp, &bits, 8);
  double got = rt(Value(nanp)).as_float();
  std::memcpy(&out, &got, 8);
  CHECK(out == bits);
  Value arr = Value(Value::F64Array{nanp, 1.0});
  got = rt(arr).as_f64s()[0];
  std::memcpy(&out, &got, 8);
  CHECK(out == bits);
}

TEST(roundtrip_arrays) {
  check_rt(Value(Value::F64Array{}));
  check_rt(Value(Value::I64Array{}));
  check_rt(Value(Value::BoolArray{}));
  check_rt(Value(Value::TextArray{}));
  check_rt(Value(Value::F64Array{1.5, NaN, Inf, -Inf, -0.0, 5e-324}));
  check_rt(Value(Value::I64Array{0, -1, INT64_MAX, INT64_MIN}));
  check_rt(Value(Value::BoolArray{1, 0, 0, 1}));
  check_rt(Value(Value::TextArray{"", "a", "", "h\xC3\xA9llo", std::string(1000, 'z'), ""}));
  check_rt(Value(Value::TextArray{""}));
  check_rt(Value::list({Value(Value::F64Array{1}), Value(Value::I64Array{2}), Value(Value::TextArray{"t"})}));
  Value::F64Array big(10'000'000);
  for (std::size_t i = 0; i < big.size(); ++i) big[i] = static_cast<double>(i) * 0.5;
  Value bv(std::move(big));
  auto t0 = std::chrono::steady_clock::now();
  std::string e = encode(bv);
  auto t1 = std::chrono::steady_clock::now();
  Value back = decode(e);
  auto t2 = std::chrono::steady_clock::now();
  CHECK(e.size() == 5 + 80'000'000);
  CHECK(identical(bv, back));
  double enc_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  double dec_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();
  std::printf("  10M doubles: encode %.0f ms, decode %.0f ms\n", enc_ms, dec_ms);
  CHECK(enc_ms < 2000 && dec_ms < 2000);
}

TEST(roundtrip_tables) {
  Table t;
  t.name = "trades";
  t.add(Column::from_time("ts", {1'000'000'000LL, 2'000'000'000LL, 3'000'000'000LL}));
  t.add(Column::from_f64("price", {1.5, NaN, 3.5}));
  t.add(Column::from_i64("qty", {1, -2, 3}));
  t.add(Column::from_bool("ok", {1, 0, 1}));
  t.add(Column::from_text("tag", {"a", "", "h\xC3\xA9"}));
  check_rt(Value(t));
  Value back = rt(Value(t));
  CHECK(back.as_table().at("ts").dtype == Dtype::Time);
  CHECK(back.as_table().at("tag").get_text(2) == "h\xC3\xA9");
  CHECK(back.as_table().at("ok").dtype == Dtype::Bool);
  // empty rows, no columns
  Table e;
  e.add(Column::from_f64("x", {}));
  e.add(Column::from_text("s", {}));
  check_rt(Value(e));
  check_rt(Value(Table{}));
  // I32/F32 columns are widened to i64/f64
  Table w;
  std::vector<std::int32_t> i32{1, -2};
  std::vector<float> f32{0.5f, 2.5f};
  Column ci = Column::owned_fixed<std::int32_t>("i", Dtype::I32, i32);
  Column cf = Column::owned_fixed<float>("f", Dtype::F32, f32);
  w.add(ci);
  w.add(cf);
  Value wb = rt(Value(w));
  CHECK(wb.as_table().at("i").dtype == Dtype::I64 && wb.as_table().at("i").get_i64(1) == -2);
  CHECK(wb.as_table().at("f").dtype == Dtype::F64 && wb.as_table().at("f").get_f64(1) == 2.5);
  // a text column that starts mid-store (sliced) encodes only its own bytes
  Table s;
  Column full = Column::from_text("s", {"aa", "bbb", "c"});
  Column sl = full;
  sl.offsets = full.offsets + 1;
  sl.rows = 2;
  s.add(sl);
  Value sb = rt(Value(s));
  CHECK(sb.as_table().at("s").get_text(0) == "bbb" && sb.as_table().at("s").get_text(1) == "c");
}

TEST(decode_errors) {
  std::string good = encode(Value::record({{"a", Value::list({1, "two", Value(Value::F64Array{1, 2})})}, {"t", Value(Value::TextArray{"x", "y"})}}));
  for (std::size_t cut = 0; cut < good.size(); ++cut) {
    bool threw = false;
    try { decode(good.substr(0, cut)); } catch (const ValueError&) { threw = true; }
    CHECK(threw);
  }
  THROWS(decode(good + std::string(1, '\0')), "trailing");
  THROWS(decode(std::string("\x63")), "unknown tag 99");
  THROWS(decode(std::string("")), "truncated");
  THROWS(decode(unhex("05 00 ffffff7f")), "claims");
  THROWS(decode(unhex("07 ffffffff")), "claims");
  THROWS(decode(unhex("09 01000000 05000000 02000000 6162")), "add up");
  THROWS(decode(unhex("0a 00000000 01000000 01000000 01000000 78 09")), "unknown column type");
  std::string deep;
  for (int i = 0; i < 300; ++i) deep += unhex("05 00 01000000");
  deep += '\0';
  THROWS(decode(deep), "nesting");
}

TEST(conversions) {
  CHECK(Value(3).to_f64() == 3.0);
  CHECK(Value(true).to_f64() == 1.0);
  CHECK(Value("2.5").to_f64() == 2.5);
  CHECK(Value(" 1e3 ").to_f64() == 1000.0);
  CHECK(Value("1_000").to_f64() == 1000.0);
  CHECK(is_nan(Value("nan").to_f64()));
  CHECK(Value("-inf").to_f64() == -Inf);
  THROWS(Value("abc").to_f64(), "cannot convert text 'abc' to float");
  THROWS(Value("").to_f64(), "cannot convert text '' to float");
  THROWS(Value("0x10").to_f64(), "cannot convert text '0x10' to float");
  THROWS(Value().to_f64(), "cannot convert none to float");
  THROWS(Value::list({1, 2}).to_f64(), "cannot convert list of 2 items to float");
  THROWS(Value::record({{"a", 1}}).to_f64(), "cannot convert record with fields a to float");
  CHECK(Value(7).to_i64() == 7);
  CHECK(Value(7.0).to_i64() == 7);
  CHECK(Value(false).to_i64() == 0);
  CHECK(Value("42").to_i64() == 42);
  CHECK(Value("+42").to_i64() == 42);
  CHECK(Value("4.0").to_i64() == 4);
  THROWS(Value(2.5).to_i64(), "cannot convert float 2.5 to int (it has a fractional part; use round(x) or floor(x))");
  THROWS(Value(1e30).to_i64(), "out of range");
  THROWS(Value(NaN).to_i64(), "nan is not a whole number");
  THROWS(Value("4.5").to_i64(), "cannot convert text '4.5' to int");
  THROWS(Value("12abc").to_i64(), "cannot convert text '12abc' to int");
  CHECK(Value(true).to_bool() && !Value(0).to_bool() && Value(0.5).to_bool());
  CHECK(Value("Yes").to_bool() && !Value("off").to_bool() && Value("TRUE").to_bool());
  THROWS(Value("maybe").to_bool(), "cannot convert text 'maybe' to bool (use true or false)");
  THROWS(Value(NaN).to_bool(), "nan");
  THROWS(Value().to_bool(), "cannot convert none to bool");
  CHECK(Value("abc").to_text() == "abc");
  CHECK(Value(5).to_text() == "5");
  CHECK(Value(2.5).to_text() == "2.5");
  CHECK(Value().to_text() == "none");
  CHECK(Value::list({1, "a"}).to_text() == "[1, \"a\"]");
  CHECK(Value(INT64_C(5)).kind() == Kind::Int && Value(5u).kind() == Kind::Int && Value(5.f).kind() == Kind::Float);
  THROWS(Value(std::uint64_t(1) << 63), "does not fit");

  CHECK((Value(Value::F64Array{1, 2}).to_vec_f64() == std::vector<double>{1, 2}));
  CHECK((Value(Value::I64Array{1, 2}).to_vec_f64() == std::vector<double>{1, 2}));
  CHECK((Value::list({1, 2.5, true}).to_vec_f64() == std::vector<double>{1, 2.5, 1}));
  CHECK((Value(Value::TextArray{"1", "2.5"}).to_vec_f64() == std::vector<double>{1, 2.5}));
  THROWS(Value::list({1, "x"}).to_vec_f64(), "element 1: cannot convert text 'x' to float");
  THROWS(Value::list({1, Value::list()}).to_vec_f64(), "element 1 is list of 0 items");
  THROWS(Value(3).to_vec_f64(), "cannot convert int 3 to list of float");
  CHECK((Value(Value::F64Array{1, 2}).to_vec_i64() == std::vector<std::int64_t>{1, 2}));
  THROWS(Value(Value::F64Array{1, 2.5}).to_vec_i64(), "element 1 is 2.5");
  CHECK((Value::list({1, 2}).to_vec_i64() == std::vector<std::int64_t>{1, 2}));
  CHECK((Value(Value::BoolArray{1, 0}).to_vec_i64() == std::vector<std::int64_t>{1, 0}));
  CHECK((Value::list({true, 0, "yes"}).to_vec_bool() == std::vector<std::uint8_t>{1, 0, 1}));
  CHECK((Value(Value::I64Array{0, 2}).to_vec_bool() == std::vector<std::uint8_t>{0, 1}));
  CHECK((Value::list({"a", 1, 2.5, true}).to_vec_text() == std::vector<std::string>{"a", "1", "2.5", "true"}));
  CHECK((Value(Value::I64Array{1, 2}).to_vec_text() == std::vector<std::string>{"1", "2"}));
  THROWS(Value::list({Value::record()}).to_vec_text(), "element 0 is record");
  THROWS(Value().to_vec_text(), "cannot convert none to list of text");
}

TEST(tables_from_values) {
  Value rec = Value::record({{"a", Value(Value::F64Array{1, 2, 3})}, {"b", Value(Value::TextArray{"x", "y", "z"})}, {"c", Value::list({1, 2, 3})},
                             {"d", Value::list({1, 2.5, Value()})}, {"e", Value::list({true, false, true})}});
  Table t = rec.to_table();
  CHECK(t.rows == 3 && t.cols.size() == 5);
  CHECK(t.at("a").dtype == Dtype::F64 && t.at("b").dtype == Dtype::Text && t.at("c").dtype == Dtype::I64);
  CHECK(t.at("d").dtype == Dtype::F64 && is_nan(t.at("d").get_f64(2)));
  CHECK(t.at("e").dtype == Dtype::Bool && t.at("e").get_bool(2));
  Value rows = Value::list({Value::record({{"k", 1}, {"v", "a"}}), Value::record({{"k", 2}, {"v", "b"}})});
  Table r = rows.to_table();
  CHECK(r.rows == 2 && r.at("k").get_i64(1) == 2 && r.at("v").get_text(0) == "a");
  THROWS(Value::record({{"a", Value(Value::F64Array{1, 2})}, {"b", Value(Value::F64Array{1})}}).to_table(), "column 'b' has 1 values but column 'a' has 2");
  THROWS(Value::record({{"a", 5}}).to_table(), "field 'a' is int 5");
  THROWS(Value::record({{"a", Value::list({1, "x"})}}).to_table(), "column 'a' mixes types");
  THROWS(Value::list({1}).to_table(), "rows must be records");
  THROWS(Value::list({Value::record({{"a", 1}}), Value::record({{"b", 1}})}).to_table(), "has no field 'a'");
  THROWS(Value(3).to_table(), "cannot convert int 3 to table");
  CHECK(Value::record().to_table().cols.empty());
  Matrix m = Value::list({Value(Value::F64Array{1, 2}), Value(Value::F64Array{3, 4})}).to_matrix();
  CHECK(m.rows == 2 && m.cols == 2 && m(1, 0) == 3);
  Value back = Value::from_matrix(m);
  CHECK(back.as_list().items.size() == 2 && back.at(1).as_f64s()[1] == 4);
  THROWS(Value::list({Value(Value::F64Array{1, 2}), Value(Value::F64Array{3})}).to_matrix(), "row 1 has 1 values but row 0 has 2");
  CHECK(Value(Value::F64Array{1, 2, 3}).to_matrix().cols == 1);
}

TEST(containers_access) {
  Value l = Value::list({1, "x", 2.5});
  CHECK(l.len() == 3 && l.at(1).as_text() == "x" && l.get(7).is_null() && l.get(-1).is_null());
  THROWS(l.at(3), "index 3 is out of range for list of 3 items");
  THROWS(l.at(-1), "out of range");
  Value a(Value::F64Array{1.5, 2.5});
  CHECK(a.len() == 2 && a.at(1).as_float() == 2.5);
  CHECK(Value(Value::TextArray{"a", "b"}).at(1).as_text() == "b");
  CHECK(Value(Value::BoolArray{0, 1}).at(1).as_bool());
  CHECK(Value("h\xC3\xA9y").len() == 3 && Value("h\xC3\xA9y").at(1).as_text() == "\xC3\xA9");
  THROWS(Value(5).len(), "has no length");
  THROWS(Value(5).at(0), "cannot be indexed");
  Value r = Value::record({{"a", 1}, {"b", "two"}});
  CHECK(r.field("b").as_text() == "two" && r.has_field("a") && !r.has_field("c") && r.len() == 2);
  THROWS(r.field("c"), "record has no field 'c' (fields: a b)");
  THROWS(Value(5).field("x"), "cannot read field 'x' of int 5");
  r.set_field("a", Value(9));
  r.set_field("c", Value(true));
  CHECK(r.field("a").as_int() == 9 && r.len() == 3);
  Value lst = Value::list();
  lst.push_back(Value(1));
  CHECK(lst.len() == 1);
  Table t;
  t.add(Column::from_f64("x", {1, 2}));
  t.add(Column::from_text("s", {"p", "q"}));
  Value tv{t};
  CHECK(tv.field("x").as_f64s()[1] == 2 && tv.field("s").as_texts()[0] == "p");
  THROWS(tv.field("nope"), "table has no column 'nope' (columns: x s)");
  CHECK(tv.at(1).field("s").as_text() == "q" && tv.at(1).field("x").as_float() == 2);
  CHECK(tv.len() == 2);
  double sum = 0;
  Value(Value::F64Array{1, 2, 3}).each([&](const Value& e) { sum += e.as_float(); });
  CHECK(sum == 6);
  int n = 0;
  Value(Value::TextArray{"a", "b"}).each([&](const Value&) { ++n; });
  CHECK(n == 2);
  THROWS(Value(1).each([](const Value&) {}), "cannot iterate");
  CHECK(Value::list({1, 2}).to_list().size() == 2 && Value(Value::I64Array{1, 2, 3}).to_list().size() == 3);
  CHECK(r.keys().size() == 3);
  CHECK(std::string(Value(Value::F64Array{}).kind_name()) == "list of float");
}

TEST(display_and_debug) {
  CHECK(Value().to_display() == "none");
  CHECK(Value(true).to_display() == "true");
  CHECK(Value(5).to_display() == "5");
  CHECK(Value(2.0).to_display() == "2");
  CHECK(Value(2.5).to_display() == "2.5");
  CHECK(Value(0.1).to_display() == "0.1");
  CHECK(Value(1e22).to_display() == "1e+22");
  CHECK(Value(NaN).to_display() == "nan");
  CHECK(Value(-Inf).to_display() == "-inf");
  CHECK(Value("text").to_display() == "text");
  CHECK(Value::list({1, 2, 3}).to_display() == "[1, 2, 3]");
  CHECK(Value::list().to_display() == "[]");
  CHECK(Value::list({"a", Value::list({true, Value()})}).to_display() == "[\"a\", [true, none]]");
  CHECK(Value::tuple({1, 2}).to_display() == "(1, 2)");
  CHECK(Value::tuple({1}).to_display() == "(1,)");
  CHECK(Value::record({{"a", 1}}).to_display() == "{a: 1}");
  CHECK(Value::record({{"a", 1}, {"b", "x"}}).to_display() == "{a: 1, b: \"x\"}");
  CHECK(Value::record().to_display() == "{}");
  CHECK(Value(Value::F64Array{1, 2.5}).to_display() == "[1, 2.5]");
  CHECK(Value(Value::I64Array{1, 2}).to_display() == "[1, 2]");
  CHECK(Value(Value::BoolArray{1, 0}).to_display() == "[true, false]");
  CHECK(Value(Value::TextArray{"a\"b"}).to_display() == "[\"a\\\"b\"]");
  Value::I64Array many(1000);
  for (int i = 0; i < 1000; ++i) many[static_cast<std::size_t>(i)] = i;
  std::string cut = Value(many).to_display(3);
  CHECK(cut == "[0, 1, 2, ... 997 more]");
  CHECK(Value(many).to_display(-1).size() > 3000);
  Table t;
  t.add(Column::from_time("ts", {1710495000LL * ns_per_sec + 123'000'000}));
  t.add(Column::from_f64("x", {1.5}));
  t.add(Column::from_text("name", {"abc"}));
  std::string g = Value(t).to_display();
  CHECK(g.find("ts") != std::string::npos && g.find("2024-03-15 09:30:00.123") != std::string::npos && g.find("abc") != std::string::npos);
  CHECK(Value(2.0).to_debug() == "2.0" && Value(2.5).to_debug() == "2.5");
  CHECK(Value(Value::F64Array{1, 2}).to_debug() == "f64[1.0, 2.0]");
  CHECK(Value(Value::I64Array{1}).to_debug() == "i64[1]");
  CHECK(Value::tuple({1, 2}).to_debug() == "(1, 2)");
  CHECK(Value::record({{"k", "v"}}).to_debug() == "{\"k\": \"v\"}");
  CHECK(Value().to_debug() == "null");
}

TEST(arithmetic) {
  CHECK(identical(Value(2) + Value(3), Value(5)));
  CHECK(identical(Value(2) + Value(3.5), Value(5.5)));
  CHECK(identical(Value(2.5) * Value(2), Value(5.0)));
  CHECK(identical(Value(7) / Value(2), Value(3.5)));
  CHECK(identical(Value(6) / Value(3), Value(2.0)));  // always float
  CHECK(identical(Value(7) - Value(10), Value(-3)));
  CHECK(identical(dyn::idiv(Value(7), Value(2)), Value(3)));
  CHECK(identical(dyn::idiv(Value(-7), Value(2)), Value(-4)));
  CHECK(identical(dyn::mod(Value(-7), Value(3)), Value(2)));
  CHECK(identical(dyn::mod(Value(7), Value(-3)), Value(-2)));
  CHECK(identical(dyn::idiv(Value(7.5), Value(2)), Value(3.0)));
  CHECK(identical(dyn::pow(Value(2), Value(10)), Value(1024)));
  CHECK(identical(dyn::pow(Value(2), Value(-1)), Value(0.5)));
  CHECK(identical(dyn::pow(Value(2), Value(70)), Value(std::pow(2.0, 70))));
  CHECK(identical(-Value(5), Value(-5)) && identical(-Value(2.5), Value(-2.5)) && identical(dyn::abs(Value(-3)), Value(3)));
  CHECK(identical(Value("ab") + Value("cd"), Value("abcd")));
  CHECK(identical(Value("n=") + Value(5), Value("n=5")));
  CHECK(identical(Value(2.5) + Value("x"), Value("2.5x")));
  CHECK(identical(Value::list({1}) + Value::list({2}), Value::list({1, 2})));
  CHECK(identical(Value(true) + Value(true), Value(2)));
  THROWS(Value(INT64_MAX) + Value(1), "integer overflow in add");
  THROWS(Value(INT64_MIN) - Value(1), "integer overflow in subtract");
  THROWS(Value(INT64_MAX) * Value(2), "integer overflow in multiply");
  THROWS(-Value(INT64_MIN), "integer overflow in negate");
  THROWS(dyn::idiv(Value(1), Value(0)), "division by zero");
  THROWS(dyn::mod(Value(1), Value(0)), "division by zero");
  CHECK(identical(Value(1) / Value(0), Value(Inf)));
  THROWS(Value("a") - Value("b"), "cannot subtract text 'a' and text 'b'");
  THROWS(Value() + Value(1), "cannot add none and int 1");
  THROWS(Value::record() * Value(2), "cannot multiply");
  // arrays: element-wise with scalar broadcast
  CHECK(identical(Value(Value::F64Array{1, 2}) * Value(2), Value(Value::F64Array{2, 4})));
  CHECK(identical(Value(2) * Value(Value::I64Array{1, 2}), Value(Value::I64Array{2, 4})));
  CHECK(identical(Value(Value::I64Array{1, 2}) + Value(Value::I64Array{10, 20}), Value(Value::I64Array{11, 22})));
  CHECK(identical(Value(Value::I64Array{1, 2}) / Value(2), Value(Value::F64Array{0.5, 1.0})));
  CHECK(identical(Value(Value::I64Array{1, 2}) + Value(0.5), Value(Value::F64Array{1.5, 2.5})));
  CHECK(identical(-Value(Value::F64Array{1, -2}), Value(Value::F64Array{-1, 2})));
  CHECK(identical(Value(Value::F64Array{1, 2}) - Value::list({0.5, 1}), Value(Value::F64Array{0.5, 1})));
  THROWS(Value(Value::F64Array{1, 2}) + Value(Value::F64Array{1}), "different lengths (2 and 1)");
  // comparisons
  CHECK(Value(1) == Value(1.0) && Value(true) == Value(1) && Value("a") == Value("a") && Value() == Value());
  CHECK(Value(1) != Value("1") && Value() != Value(0));
  CHECK(!(Value(NaN) == Value(NaN)) && Value(NaN) != Value(NaN));
  CHECK(!(Value(NaN) < Value(1)) && !(Value(NaN) >= Value(1)) && !(Value(1) <= Value(NaN)));
  CHECK(Value(1) < Value(2) && Value(2.5) > Value(2) && Value("a") < Value("b") && Value(2) <= Value(2) && Value(2) >= Value(2.0));
  THROWS(Value("a") < Value(1), "cannot compare text 'a' with int 1");
  THROWS(Value() < Value(1), "cannot compare none with int 1");
  CHECK(Value::list({1, 2}) == Value(Value::I64Array{1, 2}));
  CHECK(Value::list({1, 2}) != Value(Value::I64Array{1, 3}));
  CHECK(Value::record({{"a", 1}, {"b", 2}}) == Value::record({{"b", 2}, {"a", 1}}));
  CHECK(Value::record({{"a", 1}}) != Value::record({{"a", 2}}));
  Table t;
  t.add(Column::from_f64("x", {1, 2}));
  CHECK(Value(t) == Value(t));
}

TEST(exact_equality_and_kinds) {
  CHECK(!identical(Value(1), Value(1.0)));
  CHECK(!identical(Value::list({1}), Value(Value::I64Array{1})));
  CHECK(!identical(Value::list({1}), Value::tuple({1})));
  CHECK(identical(Value(NaN), Value(NaN)));
  CHECK(static_cast<int>(Kind::TableV) == 10 && static_cast<int>(Kind::BoolArray) == 11 && static_cast<int>(Kind::Record) == 6);
  CHECK(Value(Value::TextArray{}).kind() == Kind::TextArray && Value(Table{}).kind() == Kind::TableV);
}
