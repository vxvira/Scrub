// PyBridge against the real worker. Run from the project root (paths are relative to it) with the python found via
// SCRUB_PYTHON or `python -c "import sys;print(sys.executable)"`.
//   zig c++ -std=c++20 -O1 -Iruntime/include -Itests/cpp tests/cpp/py_test.cpp -lws2_32 -o target/tests/py_test.exe
#include <scrub/pybridge.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include "check.hpp"
using namespace scrub;
namespace fs = std::filesystem;

#ifdef _WIN32
#define POPEN _popen
#define PCLOSE _pclose
static void set_env(const char* k, const std::string& v) { _putenv_s(k, v.c_str()); }
static void unset_env(const char* k) { _putenv_s(k, ""); }
#else
#define POPEN popen
#define PCLOSE pclose
static void set_env(const char* k, const std::string& v) { setenv(k, v.c_str(), 1); }
static void unset_env(const char* k) { unsetenv(k); }
#endif

static std::string run_capture(const std::string& cmd) {
  std::string out;
  if (FILE* f = POPEN(cmd.c_str(), "r")) {
    char buf[512];
    while (std::fgets(buf, sizeof buf, f)) out += buf;
    PCLOSE(f);
  }
  while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
  return out;
}

static const std::string& python_exe() {
  static std::string exe = [] {
    if (const char* e = std::getenv("SCRUB_PYTHON")) return std::string(e);
    return run_capture("python -c \"import sys;print(sys.executable)\"");
  }();
  return exe;
}
static std::string root() { const char* r = std::getenv("SCRUB_ROOT"); return r ? r : "."; }
static std::string worker_path() { return root() + "/runtime/python/scrub_worker.py"; }
static std::string helpers_path() { return root() + "/tests/python/helpers_basic.py"; }
static std::string scratch_dir() {
  std::string d = root() + "/target/scratch/py";
  fs::create_directories(d);
  return d;
}

static std::unique_ptr<PyBridge>& bridge_slot() { static std::unique_ptr<PyBridge> p; return p; }
static PyBridge& B() {
  auto& p = bridge_slot();
  if (!p) {
    p = std::make_unique<PyBridge>(PyBridge::spawn(python_exe(), worker_path(), {}, "dict"));
    p->import_file("h", helpers_path());
  }
  return *p;
}

#define PYTHROWS(expr, sub)                                                                                        \
  do {                                                                                                             \
    ++scrub_test::checks();                                                                                        \
    bool threw_ = false;                                                                                           \
    try { (void)(expr); }                                                                                          \
    catch (const PyError& e_) {                                                                                    \
      threw_ = true;                                                                                               \
      if (std::string(e_.what()).find(sub) == std::string::npos) {                                                 \
        ++scrub_test::failures();                                                                                  \
        std::printf("  %s:%d message '%s' does not contain '%s'\n", __FILE__, __LINE__, e_.what(), sub);           \
      }                                                                                                            \
    }                                                                                                              \
    if (!threw_) { ++scrub_test::failures(); std::printf("  %s:%d no PyError from %s\n", __FILE__, __LINE__, #expr); } \
  } while (0)

static Value call(const char* fn, std::vector<Value> args = {}) { return B().call("h", fn, std::move(args)); }
static bool same(const Value& a, const Value& b) {
  bool ok = identical(a, b);
  if (!ok) std::printf("    got      %s\n    expected %s\n", a.to_debug(10).c_str(), b.to_debug(10).c_str());
  return ok;
}
#define SAME(a, b) CHECK(same((a), (b)))
static double ms_since(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
static Value I(std::initializer_list<std::int64_t> v) { return Value(Value::I64Array(v)); }
static Value F(std::initializer_list<double> v) { return Value(Value::F64Array(v)); }
static Value texts(std::initializer_list<const char*> v) {
  Value::TextArray t;
  for (const char* s : v) t.emplace_back(s);
  return Value(std::move(t));
}

TEST(spawn_hello_ping) {
  PyBridge& b = B();
  CHECK(b.spawned() && b.port() > 0 && !b.token().empty());
  CHECK(b.info().field("protocol").as_int() == 1);
  CHECK(!b.info().field("python").as_text().empty());
  CHECK(b.ping());
  std::printf("  python %s, numpy %s, pyarrow %s, pandas %s\n", b.info().field("python").to_text().c_str(),
              b.info().field("numpy").to_text().c_str(), b.info().field("pyarrow").to_text().c_str(), b.info().field("pandas").to_text().c_str());
}

TEST(scalars) {
  SAME(call("f_int"), Value(42));
  SAME(call("f_float"), Value(2.5));
  SAME(call("f_bool"), Value(true));
  SAME(call("f_text"), Value("h\xC3\xA9llo \xE4\xB8\x96\xE7\x95\x8C"));
  SAME(call("f_none"), Value());
  SAME(call("add", {Value(2), Value(3)}), Value(5));
  SAME(call("add", {Value(2), Value(3.5)}), Value(5.5));
  SAME(call("add", {Value("a"), Value("b")}), Value("ab"));
  SAME(call("big_int"), Value(std::pow(2.0, 70)));
  SAME(call("int_limits"), Value::list({Value(INT64_MAX), Value(INT64_MIN)}));
  CHECK(is_nan(call("nan_value").as_float()));
  SAME(call("inf_values"), Value::list({Value(Inf), Value(-Inf)}));
  SAME(call("echo", {Value(INT64_MIN)}), Value(INT64_MIN));
  SAME(call("echo", {Value(std::string("embedded\0nul", 12))}), Value(std::string("embedded\0nul", 12)));
  SAME(call("echo", {Value("")}), Value(""));
  CHECK(std::signbit(call("echo", {Value(-0.0)}).as_float()));
}

TEST(argument_conversions) {
  auto kind = [](Value v) { return call("kind_of", {std::move(v)}).as_text(); };
  CHECK(kind(Value(1)) == "int");
  CHECK(kind(Value(1.5)) == "float");
  CHECK(kind(Value(true)) == "bool");
  CHECK(kind(Value("x")) == "str");
  CHECK(kind(Value()) == "NoneType");
  CHECK(kind(Value::list({1})) == "list");
  CHECK(kind(Value::tuple({Value(1)})) == "tuple");
  CHECK(kind(Value::record({{"a", 1}})) == "dict");
  CHECK(kind(F({1, 2})) == "ndarray:float64");
  CHECK(kind(I({1, 2})) == "ndarray:int64");
  CHECK(kind(Value(Value::BoolArray{1, 0})) == "ndarray:bool");
  CHECK(kind(texts({"a", "b"})) == "list");
  Table t;
  t.add(Column::from_f64("x", {1, 2}));
  CHECK(kind(Value(t)) == "dict");
  // empty containers survive both ways
  SAME(call("echo", {Value::list()}), Value::list());
  SAME(call("echo", {Value::record()}), Value::record());
  SAME(call("echo", {Value(Value::F64Array{})}), Value(Value::F64Array{}));
  SAME(call("echo", {Value(Value::I64Array{})}), Value(Value::I64Array{}));
  // value echoed through python comes back unchanged (typed arrays stay typed)
  Value nested = Value::record({{"a", Value::list({1, Value::tuple({Value(2.5), Value("x")}), Value()})}, {"f", F({1, NaN, Inf})},
                                {"i", I({1, -2})}, {"b", Value(Value::BoolArray{1, 0, 1})}, {"r", Value::record({{"deep", Value(true)}})}});
  SAME(call("echo", {nested}), nested);
  Value tx = call("echo", {texts({"a", "bb", "h\xC3\xA9"})});  // text arrays come back as a list of text
  CHECK((tx.to_vec_text() == std::vector<std::string>{"a", "bb", "h\xC3\xA9"}));
  Table full;
  full.add(Column::from_time("ts", {10, 20}));
  full.add(Column::from_f64("p", {1.5, NaN}));
  full.add(Column::from_i64("n", {1, 2}));
  full.add(Column::from_bool("ok", {1, 0}));
  full.add(Column::from_text("s", {"a", ""}));
  Table back = call("echo", {Value(full)}).to_table();  // dict of columns -> table again (time columns lose their marker)
  CHECK(back.rows == 2 && back.at("p").dtype == Dtype::F64 && back.at("n").dtype == Dtype::I64 && back.at("ok").dtype == Dtype::Bool);
  CHECK(back.at("s").get_text(0) == "a" && back.at("ts").get_i64(1) == 20 && back.at("n").get_i64(1) == 2);
}

TEST(container_results) {
  SAME(call("make_list"), Value::list({Value(1), Value(2.5), Value("three"), Value(), Value(true)}));
  Value tup = call("make_tuple");
  CHECK(tup.is_tuple() && tup.len() == 2);
  SAME(call("make_dict"), Value::record({{"a", 1}, {"b", Value::list({1, 2, 3})}, {"c", Value::record({{"d", "e"}})}}));
  SAME(call("nested"), Value::record({{"rows", Value::list({Value::tuple({Value(1), Value("x")}), Value::tuple({Value(2), Value("y")})})},
                                      {"empty_list", Value::list()}, {"empty_dict", Value::record()}, {"t", Value::tuple({})}}));
  CHECK((call("dict_int_keys").keys() == std::vector<std::string>{"1", "2.5"}));  // True == 1 collides in python
  SAME(call("make_set"), Value::list({1, 2, 3}));
  SAME(call("make_range"), I({0, 1, 2, 3, 4}));
  Value am = call("array_module");
  SAME(am.at(0), F({1.5, 2.5}));
  SAME(am.at(1), I({1, 2, 3}));
  SAME(call("bytes_value"), Value("bytes \xEF\xBF\xBD ok"));
  SAME(call("make_dataclass"), Value::record({{"x", 1.5}, {"y", 2.5}}));
  SAME(call("decimal_value"), Value(1.25));
  SAME(call("temporal"), Value::list({Value(INT64_C(1710495000000000000)), Value(INT64_C(1710460800000000000)), Value(INT64_C(34200000000000)),
                                      Value(INT64_C(90000000000)), Value(INT64_C(1710495000000000000))}));
  SAME(call("np_scalars"), Value::list({Value(1.5), Value(2.5), Value(7), Value(200), Value(true), Value("s")}));
}

TEST(numpy_results) {
  SAME(call("arange_f", {Value(5)}), F({0, 1, 2, 3, 4}));
  SAME(call("arange_f32", {Value(3)}), F({0, 1, 2}));
  SAME(call("arange_i", {Value(4)}), I({0, 1, 2, 3}));
  SAME(call("small_ints"), I({1, 2, 3}));
  SAME(call("bools", {Value(4)}), Value(Value::BoolArray{1, 0, 1, 0}));
  SAME(call("text_array"), texts({"a", "bb", "\xC3\xA9"}));
  SAME(call("matrix", {Value(2), Value(3)}), Value::list({F({0, 1, 2}), F({3, 4, 5})}));
  SAME(call("non_contiguous"), F({0, 2, 4, 6, 8}));
  SAME(call("datetime_array"), I({INT64_C(1704067200000000000), INT64_C(1704153600000000000)}));
  SAME(call("returns_ndim0"), Value(5.0));
  SAME(call("scale", {F({1, 2, 3}), Value(2.0)}), F({2, 4, 6}));
  SAME(call("scale", {I({1, 2, 3}), Value(2)}), I({2, 4, 6}));
  SAME(call("total", {I({1, 2, 3})}), Value(6.0));
  SAME(call("mean_of", {F({1, 2, 3, 4})}), Value(2.5));
  SAME(call("cumsum", {F({1, 2, 3})}), F({1, 3, 6}));
  SAME(call("arange_f", {Value(0)}), Value(Value::F64Array{}));
  Value fl = call("float_list", {Value(3)});  // plain python list of floats stays a list
  CHECK(fl.is_list() && fl.len() == 3 && fl.to_vec_f64() == std::vector<double>({0, 1, 2}));
  Matrix m = call("matrix", {Value(2), Value(3)}).to_matrix();
  CHECK(m.rows == 2 && m.cols == 3 && m(1, 2) == 5);
}

TEST(table_results_and_arguments) {
  Value tv = call("table_value");
  CHECK(tv.is_table());
  const Table& t = tv.as_table();
  CHECK(t.name == "t" && t.rows == 3 && t.cols.size() == 5);
  CHECK(t.at("price").dtype == Dtype::F64 && t.at("qty").dtype == Dtype::I64 && t.at("tag").dtype == Dtype::Text);
  CHECK(t.at("ok").dtype == Dtype::Bool && t.at("ts").dtype == Dtype::Time && t.at("ts").get_i64(2) == 3000);
  CHECK(t.at("price").get_f64(1) == 2.5 && t.at("tag").get_text(2) == "c");
  Value tr = call("rows_to_table");
  CHECK(tr.is_table() && tr.as_table().at("a").dtype == Dtype::I64 && tr.as_table().at("b").get_text(1) == "y");
  PYTHROWS(call("ragged_table"), "different lengths");
  CHECK(call("column_sum", {tv, Value("price")}).as_float() == 7.5);
  CHECK(call("table_rows", {tv}).as_int() == 3);
  Value summary = call("table_summary", {tv});
  CHECK(summary.field("price").as_text() == "ndarray:float64" && summary.field("tag").as_text() == "list:list" &&
        summary.field("ts").as_text() == "ndarray:int64" && summary.field("ok").as_text() == "ndarray:bool");
  if (B().info().field("pyarrow").is_text()) {
    Value at = call("arrow_table");
    CHECK(at.is_table() && at.as_table().rows == 3);
    const Table& a = at.as_table();
    CHECK(a.at("x").dtype == Dtype::F64 && is_nan(a.at("x").get_f64(2)));
    CHECK(a.at("n").dtype == Dtype::F64 && is_nan(a.at("n").get_f64(1)) && a.at("n").get_f64(2) == 3.0);
    CHECK(a.at("s").get_text(1) == "" && a.at("s").get_text(2) == "q");
    CHECK(a.at("b").dtype == Dtype::Bool && !a.at("b").get_bool(1));
    CHECK(a.at("t").dtype == Dtype::Time && a.at("t").get_i64(0) == INT64_C(1700000000000000000));
  }
}

TEST(kwargs_defaults_dotted_state) {
  SAME(call("power", {Value(3)}), Value(9.0));
  SAME(call("power", {Value(3), Value(3)}), Value(27));
  SAME(B().call("h", "power", {Value(2)}, Value::record({{"p", 10}})), Value(1024));
  SAME(B().call("h", "echo_kw", {Value(1)}, Value::record({{"b", 20}, {"c", 30}})), Value::list({1, 20, 30}));
  SAME(call("echo_kw", {Value(1)}), Value::list({1, 10, 100}));
  SAME(B().call("h", "kw_only", {Value(2.0)}, Value::record({{"scale", 3.0}})), Value(6.0));
  SAME(call("varargs", {Value(1), Value(2), Value(3)}), Value::list({Value(3), Value::list()}));
  SAME(call("model.predict", {Value(2.0)}), Value(6.0));
  SAME(call("stats.double", {Value(4)}), Value(8));
  SAME(call("stats.nested.inc", {Value(1)}), Value(2));
  SAME(call("bump"), Value(1));
  SAME(call("bump"), Value(2));
  SAME(call("bump"), Value(3));  // module state persists between calls
}

TEST(errors_with_traceback) {
  try {
    call("boom");
    CHECK(false);
  } catch (const PyError& e) {
    std::string w = e.what(), tb = e.traceback();
    CHECK(w == "h.boom: ValueError: boom from helper");
    CHECK(tb.find("Traceback (most recent call last)") == 0 && tb.find("helpers_basic.py") != std::string::npos);
    CHECK(tb.find("in boom") != std::string::npos && tb.find("ValueError: boom from helper") != std::string::npos);
    CHECK(tb.find("scrub_worker.py") == std::string::npos);  // only the user's frames
    CHECK(e.full().find(w) == 0 && e.full().find("Traceback") != std::string::npos);
  }
  try {
    call("deep_boom");
    CHECK(false);
  } catch (const PyError& e) {
    CHECK(e.traceback().find("in deep_boom") != std::string::npos && e.traceback().find("in _inner") != std::string::npos);
    CHECK(std::string(e.what()).find("ZeroDivisionError") != std::string::npos);
  }
  PYTHROWS(call("raise_oserror"), "FileNotFoundError");  // an OSError from user code is not a connection failure
  CHECK(B().ping());
  PYTHROWS(call("bad_return"), "cannot convert object returned by h.bad_return; return a number, text, list, dict, array or table");
  PYTHROWS(call("bad_nested"), "[at result[2]['k']]");
  PYTHROWS(call("gen"), "generator function");
  PYTHROWS(call("returns_generator"), "cannot convert generator returned by h.returns_generator");
  PYTHROWS(call("module_return"), "cannot convert module returned by");
  PYTHROWS(call("complex_return"), "cannot convert complex returned by");
  PYTHROWS(call("exits"), "SystemExit: 3");
  CHECK(B().ping());
  PYTHROWS(call("nope"), "has no function 'nope'");
  PYTHROWS(call("boomm"), "did you mean 'boom'?");
  PYTHROWS(call("_inner", {Value(1)}), "private");
  PYTHROWS(call("model.__class__"), "private");
  PYTHROWS(call("not_callable"), "is a int, not a function");
  PYTHROWS(call("add", {Value(1)}), "TypeError");
  PYTHROWS(call("add", {Value(1), Value(2), Value(3)}), "TypeError");
  PYTHROWS(B().call("zzz", "f", {}), "unknown python alias 'zzz'");
  PYTHROWS(B().import_file("x", root() + "/tests/python/does_not_exist.py"), "python file not found");
  PYTHROWS(B().import_module("x", "no_such_module_anywhere"), "cannot import python module");
  PYTHROWS(call("add", {Value::list({1}), Value(1)}), "TypeError");
  CHECK(B().ping());
}

TEST(output_noise_is_captured) {
  std::string out, err;
  B().set_log_sink([&](const std::string& t, bool is_err) { (is_err ? err : out) += t; });
  Value r = call("noisy", {Value(3)});
  B().set_log_sink(nullptr);
  CHECK(r.as_int() == 3);  // the protocol was not corrupted by prints
  CHECK(out == "line 0\nline 1\nline 2\npartial");
  CHECK(err == "to stderr\n");
  // lots of output in one call
  out.clear();
  B().set_log_sink([&](const std::string& t, bool is_err) { if (!is_err) out += t; });
  CHECK(call("noisy", {Value(20000)}).as_int() == 20000);
  B().set_log_sink(nullptr);
  CHECK(out.rfind("line 19999\n") != std::string::npos);
  CHECK(std::count(out.begin(), out.end(), '\n') == 20000);
}

TEST(reload_on_change) {
  std::string dir = scratch_dir();
  auto write = [&](const std::string& name, const std::string& text) {
    std::ofstream f(dir + "/" + name, std::ios::binary | std::ios::trunc);
    f << text;
  };
  write("reload_helper.py", "def version():\n    return 1\n");
  B().import_file("r", dir + "/reload_helper.py");
  CHECK(B().call("r", "version", {}).as_int() == 1);
  B().import_file("r", dir + "/reload_helper.py");  // unchanged: cached
  CHECK(B().call("r", "version", {}).as_int() == 1);
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  write("reload_helper.py", "def version():\n    return 22\n");
  B().import_file("r", dir + "/reload_helper.py");
  CHECK(B().call("r", "version", {}).as_int() == 22);
  // a sibling module the helper imports is reloaded too
  write("sib_dep.py", "VALUE = 1\n");
  write("sib_main.py", "import sib_dep\n\ndef get():\n    return sib_dep.VALUE\n");
  B().import_file("s", dir + "/sib_main.py");
  CHECK(B().call("s", "get", {}).as_int() == 1);
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  write("sib_dep.py", "VALUE = 333\n");
  B().import_file("s", dir + "/sib_main.py");
  CHECK(B().call("s", "get", {}).as_int() == 333);
  // a file with a syntax error reports the error, then recovers when fixed
  write("broken.py", "def f(:\n    pass\n");
  PYTHROWS(B().import_file("br", dir + "/broken.py"), "SyntaxError");
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  write("broken.py", "def f():\n    return 'fixed'\n");
  B().import_file("br", dir + "/broken.py");
  CHECK(B().call("br", "f", {}).as_text() == "fixed");
  // an exception at import time is reported with its traceback
  write("import_fails.py", "x = 1\nraise RuntimeError('at import')\n");
  try {
    B().import_file("bad", dir + "/import_fails.py");
    CHECK(false);
  } catch (const PyError& e) {
    CHECK(std::string(e.what()).find("RuntimeError: at import") != std::string::npos);
    CHECK(e.traceback().find("import_fails.py") != std::string::npos);
  }
}

TEST(modules_and_describe) {
  B().import_module("m", "math");
  SAME(B().call("m", "sqrt", {Value(16.0)}), Value(4.0));
  SAME(B().call("m", "sqrt", {Value(16)}), Value(4.0));
  PYTHROWS(B().call("m", "pi", {}), "is a float, not a function");
  B().import_module("np", "numpy");
  SAME(B().call("np", "mean", {F({1, 2, 3})}), Value(2.0));
  SAME(B().call("np", "linalg.norm", {F({3, 4})}), Value(5.0));
  SAME(B().call("np", "cumsum", {I({1, 2, 3})}), I({1, 3, 6}));
  B().import_module("st", "statistics");
  SAME(B().call("st", "median", {F({5, 1, 3})}), Value(3.0));
  Value d = B().describe("h");
  CHECK(d.is_list() && d.len() > 20);
  bool found_power = false;
  for (const Value& f : d.as_list().items) {
    if (f.field("name").as_text() == "power") {
      found_power = true;
      CHECK(f.field("params").len() == 2 && f.field("params").at(1).field("default").as_text() == "2.0");
      CHECK(f.field("returns").as_text() == "any");
    }
    CHECK(f.field("name").as_text().rfind("_", 0) != 0);  // no private names
  }
  CHECK(found_power);
}

TEST(tables_as_numpy_mode) {
  PyBridge nb = PyBridge::spawn(python_exe(), worker_path(), {root() + "/tests/python"}, "numpy");
  nb.import_file("h", helpers_path());
  CHECK(nb.info().field("tables_as").as_text() == "numpy");
  Table t;
  t.add(Column::from_time("ts", {1000, 2000}));
  t.add(Column::from_text("s", {"a", "b"}));
  t.add(Column::from_f64("x", {1.5, 2.5}));
  Value s = nb.call("h", "table_summary", {Value(t)});
  CHECK(s.field("ts").as_text() == "ndarray:datetime64[ns]");
  CHECK(s.field("s").as_text() == "ndarray:object");
  CHECK(s.field("x").as_text() == "ndarray:float64");
  // extra import path from the constructor: the module can be imported by name
  nb.import_module("hb", "helpers_basic");
  SAME(nb.call("hb", "f_int", {}), Value(42));
}

TEST(timeout_and_worker_death) {
  {
    PyBridge b = PyBridge::spawn(python_exe(), worker_path());
    b.import_file("h", helpers_path());
    b.set_timeout(0.5);
    auto t0 = std::chrono::steady_clock::now();
    PYTHROWS(b.call("h", "sleep_for", {Value(5)}), "timed out after 0.5 s");
    CHECK(ms_since(t0) < 3000);
    PYTHROWS(b.call("h", "add", {Value(1), Value(2)}), "timed out");  // the connection is gone, with a reason
  }
  {
    PyBridge b = PyBridge::spawn(python_exe(), worker_path());
    b.import_file("h", helpers_path());
    PYTHROWS(b.call("h", "hard_exit", {Value(7)}), "exited with code 7");
    PYTHROWS(b.call("h", "add", {Value(1), Value(2)}), "closed the connection");
  }
  {
    PyBridge b = PyBridge::spawn(python_exe(), worker_path());
    CHECK(b.ping());
    b.terminate();
    PYTHROWS(b.call("h", "add", {Value(1), Value(2)}), "terminated");
  }
  PYTHROWS(PyBridge::spawn("definitely_not_a_python_executable_xyz", worker_path()), "cannot start python");
  PYTHROWS(PyBridge::spawn(python_exe(), root() + "/runtime/python/no_such_worker.py"), "exited with code");
  PYTHROWS(PyBridge::connect("127.0.0.1", 1, "x"), "cannot connect");
}

TEST(spawn_from_environment) {
  unset_env("SCRUB_PY_ADDR");
  set_env("SCRUB_PYTHON", python_exe());
  set_env("SCRUB_PY_WORKER", worker_path());
#ifdef _WIN32
  set_env("SCRUB_PY_PATHS", root() + "/tests/python;" + root() + "/target");
#else
  set_env("SCRUB_PY_PATHS", root() + "/tests/python:" + root() + "/target");
#endif
  PyBridge b = PyBridge::from_env();
  CHECK(b.spawned());
  b.import_module("hb", "helpers_basic");
  SAME(b.call("hb", "add", {Value(20), Value(22)}), Value(42));
  unset_env("SCRUB_PY_PATHS");
  unset_env("SCRUB_PYTHON");
  unset_env("SCRUB_PY_WORKER");
  PYTHROWS(PyBridge::from_env(), "SCRUB_PY_WORKER");
}

TEST(external_session_worker) {
  // a worker started by "the app", programs connect through SCRUB_PY_ADDR / SCRUB_PY_TOKEN
  const std::string token = "test-token-1234";
  std::string cmd = "\"\"" + python_exe() + "\" \"" + worker_path() + "\" --token " + token + " --path \"" + root() + "/tests/python\"\"";
  FILE* f = POPEN(cmd.c_str(), "r");
  CHECK(f != nullptr);
  if (!f) return;
  char line[256] = {0};
  CHECK(std::fgets(line, sizeof line, f) != nullptr);
  CHECK(std::string(line).rfind("READY ", 0) == 0);
  int port = std::atoi(line + 6);
  CHECK(port > 0);
  PYTHROWS(PyBridge::connect("127.0.0.1", port, "wrong-token"), "authentication failed");
  {
    PyBridge b1 = PyBridge::connect("127.0.0.1", port, token);
    CHECK(!b1.spawned());
    b1.import_file("h", helpers_path());
    SAME(b1.call("h", "bump", {}), Value(1));
  }  // disconnect: the worker keeps its state
  set_env("SCRUB_PY_ADDR", "127.0.0.1:" + std::to_string(port));
  set_env("SCRUB_PY_TOKEN", token);
  set_env("SCRUB_PY_TIMEOUT", "30");
  CHECK(py().timeout() == 30.0);
  py().import_file("h", helpers_path());  // cached by path and mtime
  SAME(py().call("h", "bump", {}), Value(2));
  SAME(py().call("h", "add", {Value(1), Value(2)}), Value(3));
  py().shutdown_worker();
  PCLOSE(f);
  unset_env("SCRUB_PY_ADDR");
  unset_env("SCRUB_PY_TOKEN");
  unset_env("SCRUB_PY_TIMEOUT");
}

TEST(performance) {
  const std::size_t N = 10'000'000;
  Value::F64Array xs(N);
  for (std::size_t i = 0; i < N; ++i) xs[i] = static_cast<double>(i) * 0.5;
  std::vector<Value> args;
  args.emplace_back(std::move(xs));
  args.emplace_back(2.0);
  auto t0 = std::chrono::steady_clock::now();
  Value r = B().call("h", "scale", std::move(args));
  double round_ms = ms_since(t0);
  CHECK(r.as_f64s().size() == N && r.as_f64s()[N - 1] == static_cast<double>(N - 1));
  double mb = static_cast<double>(N) * 8 / 1e6;
  std::printf("  PERF 10M doubles sent and returned (x*2): %.0f ms (%.0f MB each way, %.0f MB/s both directions)\n", round_ms, mb, 2 * mb / (round_ms / 1000));

  t0 = std::chrono::steady_clock::now();
  Value up = B().call("h", "big_sum", {std::move(r)});
  double up_ms = ms_since(t0);
  CHECK(up.as_float() == 49999995000000.0);
  std::printf("  PERF 10M doubles upload only (sum): %.0f ms (%.0f MB/s)\n", up_ms, mb / (up_ms / 1000));

  t0 = std::chrono::steady_clock::now();
  Value down = B().call("h", "arange_f", {Value(static_cast<std::int64_t>(N))});
  double down_ms = ms_since(t0);
  CHECK(down.as_f64s().size() == N && down.as_f64s()[N - 1] == static_cast<double>(N - 1));
  std::printf("  PERF 10M doubles download only (arange): %.0f ms (%.0f MB/s)\n", down_ms, mb / (down_ms / 1000));
  CHECK(round_ms < 15000);

  const int calls = 10000;
  std::vector<double> lat;
  lat.reserve(calls);
  auto c0 = std::chrono::steady_clock::now();
  for (int i = 0; i < calls; ++i) {
    auto s = std::chrono::steady_clock::now();
    Value v = B().call("h", "add", {Value(i), Value(1)});
    lat.push_back(ms_since(s));
    if (v.as_int() != i + 1) { CHECK(false); break; }
  }
  double total_ms = ms_since(c0);
  std::sort(lat.begin(), lat.end());
  std::printf("  PERF %d small calls: %.0f ms total, %.0f calls/s, latency median %.3f ms, p99 %.3f ms\n", calls, total_ms,
              calls / (total_ms / 1000), lat[lat.size() / 2], lat[lat.size() * 99 / 100]);
  CHECK(total_ms < 60000);

  // a mid-size call with a table argument and a record result
  Table t;
  std::vector<double> col(1'000'000);
  for (std::size_t i = 0; i < col.size(); ++i) col[i] = static_cast<double>(i);
  t.add(Column::from_f64("price", std::move(col)));
  t0 = std::chrono::steady_clock::now();
  Value cs = B().call("h", "column_sum", {Value(std::move(t)), Value("price")});
  std::printf("  PERF 1M-row table argument: %.0f ms\n", ms_since(t0));
  CHECK(cs.as_float() == 499999500000.0);
}

TEST(shutdown_cleanly) {
  bridge_slot().reset();  // destructor stops the spawned worker
  CHECK(true);
}
