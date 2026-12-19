"""scrub_value encoding tests (no pytest needed): python tests/python/test_value.py"""
import array
import datetime
import decimal
import math
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "runtime", "python"))
import scrub_value as sv  # noqa: E402

np = sv.np
FAILS = 0
CHECKS = 0


def check(cond, msg=""):
    global FAILS, CHECKS
    CHECKS += 1
    if not cond:
        FAILS += 1
        import traceback
        print("  FAIL %s  (%s)" % (msg, traceback.extract_stack()[-2].lineno))


def raises(fn, text, exc=Exception):
    try:
        fn()
    except exc as e:
        check(text in str(e), "message %r should contain %r" % (str(e), text))
        return
    check(False, "expected an exception containing %r" % text)


def h(s):
    return bytes.fromhex(s.replace(" ", ""))


# golden vectors shared with tests/cpp/value_test.cpp
GOLDEN = [
    ("null", None, "00"),
    ("true", True, "01 01"),
    ("int5", 5, "02 0500000000000000"),
    ("float1.5", 1.5, "03 000000000000f83f"),
    ("text", "hi", "04 02000000 6869"),
    ("list", [1, True], "05 00 02000000 02 0100000000000000 01 01"),
    ("tuple", (1,), "05 01 01000000 02 0100000000000000"),
    ("record", {"a": None}, "06 01000000 01000000 61 00"),
]
GOLDEN_ARRAYS = [
    ("f64arr", "07 01000000 000000000000f03f"),
    ("i64arr", "08 02000000 0100000000000000 0200000000000000"),
    ("textarr", "09 02000000 03000000 01000000 02000000 616263"),
    ("boolarr", "0b 03000000 010001"),
    ("table", "0a 01000000 74 02000000 02000000 01000000 78 01 000000000000f03f 0000000000000040 "
              "01000000 73 04 03000000 01000000 02000000 616263"),
]


def test_golden():
    print("golden")
    for name, obj, hx in GOLDEN:
        check(sv.encode(obj) == h(hx), "encode " + name)
        got = sv.decode(h(hx))
        check(got == obj and type(got) is type(obj), "decode " + name)
    if np is not None:
        check(sv.encode(np.array([1.0])) == h(GOLDEN_ARRAYS[0][1]), "encode f64 array")
        check(sv.encode(np.array([1, 2])) == h(GOLDEN_ARRAYS[1][1]), "encode i64 array")
        check(sv.encode(np.array(["a", "bc"])) == h(GOLDEN_ARRAYS[2][1]), "encode text array")
        check(sv.encode(np.array([True, False, True])) == h(GOLDEN_ARRAYS[3][1]), "encode bool array")
    t = sv.Table({"x": [1.0, 2.0], "s": ["a", "bc"]}, name="t")
    check(sv.encode(t) == h(GOLDEN_ARRAYS[4][1]), "encode table")
    d = sv.decode(h(GOLDEN_ARRAYS[4][1]))
    check(list(d) == ["x", "s"] and list(d["x"]) == [1.0, 2.0] and d["s"] == ["a", "bc"], "decode table")
    check(list(sv.decode(h(GOLDEN_ARRAYS[1][1]))) == [1, 2], "decode i64 array")
    check(sv.decode(h(GOLDEN_ARRAYS[2][1])) == ["a", "bc"], "decode text array")
    check([bool(x) for x in sv.decode(h(GOLDEN_ARRAYS[3][1]))] == [True, False, True], "decode bool array")


def rt(obj, what=""):
    return sv.decode(sv.encode(obj))


def test_roundtrip():
    print("round trips")
    for obj in [None, True, False, 0, -1, 2 ** 63 - 1, -(2 ** 63), 0.0, -0.0, 1e308, 5e-324, "", "plain", "héllo 世界 \U0001F600",
                [], (), {}, [[]], [{}], {"a": {"b": {"c": [1, (2, 3)]}}}, [None, [None]], ("a", ["b", ("c",)])]:
        got = rt(obj)
        check(got == obj and type(got) is type(obj), "round trip %r -> %r" % (obj, got))
    check(math.isnan(rt(float("nan"))), "nan")
    check(rt(float("inf")) == float("inf") and rt(float("-inf")) == float("-inf"), "inf")
    check(math.copysign(1, rt(-0.0)) == -1, "negative zero")
    big = rt(2 ** 70)
    check(isinstance(big, float) and big == float(2 ** 70), "big int becomes float")
    check(rt([1, "x" * 100000])[1] == "x" * 100000, "long text")
    # ordered record keys
    check(list(rt({"z": 1, "a": 2, "m": 3})) == ["z", "a", "m"], "record order")
    # unicode keys, empty key
    check(rt({"": 1, "é": 2}) == {"": 1, "é": 2}, "odd keys")
    # tuple flag preserved deep
    got = rt({"t": [(1, (2,))]})
    check(isinstance(got["t"][0], tuple) and isinstance(got["t"][0][1], tuple), "nested tuples")
    # conversions on the way out
    check(rt({1: "a", 2.5: "b"}) == {"1": "a", "2.5": "b"}, "non text keys become text")
    check(rt({3, 1, 2}) == [1, 2, 3], "set becomes sorted list")
    check(rt(range(4)).tolist() == [0, 1, 2, 3] if np is not None else rt(range(4)) == [0, 1, 2, 3], "range")
    check(rt(decimal.Decimal("1.25")) == 1.25, "decimal")
    check(rt(b"bytes \xff ok") == "bytes � ok", "bytes")
    check(rt(datetime.datetime(2024, 3, 15, 9, 30, tzinfo=datetime.timezone.utc)) == 1710495000 * 10 ** 9, "datetime")
    check(rt(datetime.datetime(2024, 3, 15, 9, 30)) == 1710495000 * 10 ** 9, "naive datetime is utc")
    check(rt(datetime.date(2024, 3, 15)) == 1710460800 * 10 ** 9, "date")
    check(rt(datetime.time(9, 30)) == (9 * 3600 + 30 * 60) * 10 ** 9, "clock")
    check(rt(datetime.timedelta(seconds=90, microseconds=5)) == 90 * 10 ** 9 + 5000, "timedelta")
    check(rt(array.array("d", [1.5, 2.5])).__len__() == 2, "array.array d")
    check(list(rt(array.array("q", [1, 2, 3]))) == [1, 2, 3], "array.array q")
    check(list(rt(array.array("f", [0.5]))) == [0.5], "array.array f")


def test_numpy():
    if np is None:
        return
    print("numpy")
    a = np.arange(10, dtype=np.float64)
    g = rt(a)
    check(isinstance(g, np.ndarray) and g.dtype == np.float64 and (g == a).all(), "f64")
    check(rt(np.arange(5, dtype=np.float32)).dtype == np.float64, "float32 widened")
    check(rt(np.arange(5, dtype=np.int8)).dtype == np.int64, "int8 widened")
    check(rt(np.array([1, 2], dtype=np.uint64)).dtype == np.int64, "uint64 small")
    check(rt(np.array([2 ** 63], dtype=np.uint64)).dtype == np.float64, "uint64 huge becomes float")
    g = rt(np.array([True, False]))
    check(g.dtype == np.bool_ and list(g) == [True, False], "bool")
    check(rt(np.array(["a", "é"])) == ["a", "é"], "text array")
    check(rt(np.array([b"a", b"b"])) == ["a", "b"], "bytes array")
    m = rt(np.arange(6.0).reshape(2, 3))
    check(isinstance(m, list) and len(m) == 2 and m[1].tolist() == [3.0, 4.0, 5.0], "2d")
    t3 = rt(np.zeros((2, 2, 2)))
    check(isinstance(t3, list) and isinstance(t3[0], list) and t3[0][0].shape == (2,), "3d")
    check(rt(np.arange(10.0)[::2]).tolist() == [0.0, 2.0, 4.0, 6.0, 8.0], "non contiguous")
    check(rt(np.array([], dtype=np.float64)).shape == (0,), "empty f64")
    check(rt(np.array([], dtype=np.int64)).shape == (0,), "empty i64")
    check(rt(np.array([], dtype=str)) == [], "empty text")
    check(rt(np.array(["2024-01-01"], dtype="datetime64[D]")).tolist() == [1704067200 * 10 ** 9], "datetime64 array")
    check(rt(np.array(5.0)) == 5.0, "0-d array")
    for s, want in [(np.float64(1.5), 1.5), (np.float32(2.5), 2.5), (np.int64(7), 7), (np.uint8(200), 200), (np.bool_(True), True), (np.str_("s"), "s")]:
        got = rt(s)
        check(got == want and type(got) in (int, float, bool, str), "np scalar %r" % (s,))
    check(rt(np.datetime64("2024-03-15T09:30:00")) == 1710495000 * 10 ** 9, "datetime64 scalar")
    obj = rt(np.array([1, "a", None], dtype=object))
    check(obj == [1, "a", None], "object array")
    nan = rt(np.array([np.nan, 1.0]))
    check(math.isnan(nan[0]) and nan[1] == 1.0, "nan in array")
    # big: 10M doubles
    big = np.random.default_rng(1).random(10_000_000)
    t0 = time.perf_counter()
    e = sv.encode(big)
    t1 = time.perf_counter()
    g = sv.decode(e)
    t2 = time.perf_counter()
    check((g == big).all(), "10M round trip")
    print("  10M doubles: encode %.0f ms, decode %.0f ms (%d MB)" % ((t1 - t0) * 1e3, (t2 - t1) * 1e3, len(e) >> 20))
    parts = sv.encode_parts(big)
    check(len(parts) == 2 and isinstance(parts[1], memoryview), "big arrays are passed through without a copy")


def test_tables():
    print("tables")
    t = sv.Table({"price": [1.5, 2.5, None], "qty": [1, 2, 3], "tag": ["a", None, "c"], "ok": [True, False, True], "ts": [1, 2, 3]},
                 name="t", time=["ts"])
    d = rt(t)
    check(list(d) == ["price", "qty", "tag", "ok", "ts"], "columns kept in order")
    check(math.isnan(d["price"][2]) and d["price"][0] == 1.5, "float nulls are nan")
    check(list(d["qty"]) == [1, 2, 3], "ints")
    check(d["tag"] == ["a", "", "c"], "text nulls are empty")
    check([bool(x) for x in d["ok"]] == [True, False, True], "bools")
    # time dtype survives: check the encoded dtype byte
    e = sv.encode(t)
    check(b"\x03" in e, "time column present")
    # decode modes
    if np is not None:
        d2 = sv.decode(e, "numpy")
        check(d2["ts"].dtype == np.dtype("datetime64[ns]"), "numpy mode gives datetime64")
        check(d2["tag"].dtype == object, "numpy mode text is object array")
        d3 = sv.decode(e, "dict")
        check(d3["ts"].dtype == np.int64 and isinstance(d3["tag"], list), "dict mode")
    try:
        import pandas as pd
    except Exception:
        pd = None
    d4 = sv.decode(e, "pandas")
    if pd is None:
        check(isinstance(d4, dict), "pandas mode falls back to dict when pandas is missing")
    else:
        check(isinstance(d4, pd.DataFrame) and list(d4.columns) == ["price", "qty", "tag", "ok", "ts"], "pandas mode gives a DataFrame")
        check(str(d4["ts"].dtype).startswith("datetime64"), "pandas time column is datetime64")
        back = sv.decode(sv.encode(d4))
        check(list(back["qty"]) == [1, 2, 3] and back["tag"] == ["a", "", "c"] and math.isnan(back["price"][2]), "DataFrame round trip")
        check(back["ts"].dtype == np.int64 and back["ts"][0] == 1, "datetime64 column returns as time (int ns)")
        ser = pd.Series([1.5, 2.5])
        check(rt(ser).tolist() == [1.5, 2.5], "Series")
        check(rt(pd.Series(["a", "b"])) == ["a", "b"], "text Series")
        check(rt(pd.Series([1, 2], dtype="Int64")).tolist() == [1, 2], "nullable int Series")
        check(math.isnan(rt(pd.Series([1, None], dtype="Int64"))[1]), "nullable int Series with NA")
        df = pd.DataFrame({"a": [1, 2], "b": ["x", None], "c": pd.to_datetime(["2024-01-01", "2024-01-02"])})
        g = rt(df)
        check(list(g["a"]) == [1, 2] and g["b"] == ["x", ""] and g["c"][0] == 1704067200 * 10 ** 9, "DataFrame with text nulls and datetimes")
    # empty table and zero-column table
    check(len(rt(sv.Table({"a": []}))["a"]) == 0, "empty column")
    check(rt(sv.Table({})) == {}, "no columns")
    raises(lambda: sv.encode(sv.Table({"a": [1, 2, 3], "b": [1, 2]}), "h.f"), "different lengths", sv.ScrubEncodeError)
    raises(lambda: sv.encode(sv.Table({"a": [1, "x"]}), "h.f"), "mixes types", sv.ScrubEncodeError)
    try:
        import pyarrow as pa
    except Exception:
        pa = None
    if pa is not None and np is not None:
        at = pa.table({"x": pa.array([1.0, 2.0, None]), "n": pa.array([1, None, 3]), "s": pa.array(["p", None, "q"]),
                       "b": pa.array([True, None, False]),
                       "t": pa.array([1_700_000_000_000, 1_700_000_001_000, None], type=pa.timestamp("ms"))})
        d = sv.decode(sv.encode(at), "numpy")
        check(d["x"].dtype == np.float64 and math.isnan(d["x"][2]), "arrow float")
        check(d["n"].dtype == np.float64 and math.isnan(d["n"][1]) and d["n"][2] == 3.0, "arrow int with null becomes float")
        check(list(d["s"]) == ["p", "", "q"], "arrow text nulls")
        check([bool(x) for x in d["b"]] == [True, False, False], "arrow bool nulls")
        check(d["t"].dtype == np.dtype("datetime64[ns]") and d["t"][0] == np.datetime64("2023-11-14T22:13:20"), "arrow timestamp")
        check(rt(pa.array([1, 2, 3])).tolist() == [1, 2, 3], "arrow int array")
        check(rt(pa.array(["a", "b"])) == ["a", "b"], "arrow text array")
        batch = pa.RecordBatch.from_pydict({"a": [1, 2]})
        check(list(rt(batch)["a"]) == [1, 2], "arrow record batch")
        raises(lambda: sv.encode(pa.table({"l": pa.array([[1], [2]])}), "h.f"), "not supported", sv.ScrubEncodeError)


def test_errors():
    print("errors")
    raises(lambda: sv.encode(object(), "helpers.score"), "cannot convert object returned by helpers.score; return a number, text, list, dict, array or table", sv.ScrubEncodeError)
    raises(lambda: sv.encode((i for i in range(3)), "helpers.g"), "cannot convert generator returned by helpers.g", sv.ScrubEncodeError)
    raises(lambda: sv.encode([1, {"k": object()}], "h.f"), "[at result[1]['k']]", sv.ScrubEncodeError)
    raises(lambda: sv.encode(1 + 2j, "h.f"), "cannot convert complex returned by h.f", sv.ScrubEncodeError)
    raises(lambda: sv.encode({(1, 2): 3}, "h.f"), "dict keys must be text or numbers", sv.ScrubEncodeError)
    raises(lambda: sv.encode(10 ** 400, "h.f"), "integer too large", sv.ScrubEncodeError)
    cyc = []
    cyc.append(cyc)
    raises(lambda: sv.encode(cyc, "h.f"), "circular", sv.ScrubEncodeError)
    if np is not None:
        raises(lambda: sv.encode(np.array([1 + 2j]), "h.f"), "not supported", sv.ScrubEncodeError)
    good = sv.encode({"a": [1, 2, "three"]})
    for cut in range(len(good)):
        try:
            sv.decode(good[:cut])
            check(False, "truncated at %d must fail" % cut)
        except sv.ScrubDecodeError:
            pass
    raises(lambda: sv.decode(good + b"\x00"), "trailing", sv.ScrubDecodeError)
    raises(lambda: sv.decode(b"\x63"), "unknown tag 99", sv.ScrubDecodeError)
    raises(lambda: sv.decode(b"\x05\x00\xff\xff\xff\x7f"), "claims", sv.ScrubDecodeError)
    raises(lambda: sv.decode(b"\x09\x01\x00\x00\x00\x05\x00\x00\x00\x02\x00\x00\x00ab"), "add up", sv.ScrubDecodeError)
    raises(lambda: sv.decode(b"", "dict"), "truncated", sv.ScrubDecodeError)
    raises(lambda: sv.decode(b"\x00", "bogus"), "tables_as", ValueError)
    deep = b"\x05\x00\x01\x00\x00\x00" * 300 + b"\x00"
    raises(lambda: sv.decode(deep), "nesting", sv.ScrubDecodeError)
    # invalid utf-8 in text decodes with replacement instead of failing
    check(sv.decode(b"\x04\x02\x00\x00\x00\xff\xfe") == "��", "invalid utf-8")


def test_nonumpy_child():
    if "--nonumpy" in sys.argv:
        return
    print("no numpy fallback (child process)")
    env = dict(os.environ, SCRUB_NO_NUMPY="1")
    r = subprocess.run([sys.executable, os.path.abspath(__file__), "--nonumpy"], env=env, capture_output=True, text=True)
    sys.stdout.write(r.stdout)
    check(r.returncode == 0, "no numpy child failed:\n" + r.stdout + r.stderr)


def nonumpy_checks():
    assert sv.np is None
    check(rt([1.5, 2.5]) == [1.5, 2.5], "list")
    f = sv.decode(h(GOLDEN_ARRAYS[0][1]))
    check(f == [1.0], "f64 array becomes list")
    check(sv.decode(h(GOLDEN_ARRAYS[3][1])) == [True, False, True], "bool array becomes list")
    check(sv.decode(h(GOLDEN_ARRAYS[1][1])) == [1, 2], "i64 array becomes list")
    t = sv.Table({"x": [1.0, 2.0], "s": ["a", "bc"]}, name="t")
    check(sv.encode(t) == h(GOLDEN_ARRAYS[4][1]), "encode table without numpy")
    d = sv.decode(sv.encode(t), "numpy")
    check(d == {"x": [1.0, 2.0], "s": ["a", "bc"]}, "numpy mode without numpy gives lists")
    check(sv.decode(sv.encode(array.array("d", [1.5]))) == [1.5], "array.array")


if __name__ == "__main__":
    if "--nonumpy" in sys.argv:
        nonumpy_checks()
        print("%d checks, %d failures" % (CHECKS, FAILS))
        sys.exit(1 if FAILS else 0)
    test_golden()
    test_roundtrip()
    test_numpy()
    test_tables()
    test_errors()
    test_nonumpy_child()
    print("%d checks, %d failures" % (CHECKS, FAILS))
    sys.exit(1 if FAILS else 0)
