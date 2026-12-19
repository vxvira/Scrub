"""Sample helper module used by the python bridge tests (value conversions, errors, output noise)."""
import array
import dataclasses
import datetime
import decimal
import sys
import types

import numpy as np

try:
    import pyarrow as pa
except Exception:  # pragma: no cover
    pa = None

import scrub_value


# ---- scalars -----------------------------------------------------------------------------------------------------
def add(a, b):
    return a + b


def f_int():
    return 42


def f_float():
    return 2.5


def f_bool():
    return True


def f_text():
    return "héllo 世界"


def f_none():
    return None


def echo(x):
    return x


def echo_kw(a, b=10, *, c=100):
    return [a, b, c]


def kind_of(x):
    """Name of the python type an argument arrived as."""
    if isinstance(x, np.ndarray):
        return "ndarray:" + str(x.dtype)
    return type(x).__name__


def big_int():
    return 2 ** 70


def int_limits():
    return [2 ** 63 - 1, -(2 ** 63)]


def nan_value():
    return float("nan")


def inf_values():
    return [float("inf"), float("-inf")]


def power(x, p=2.0):
    return x ** p


def kw_only(x, *, scale=1.0):
    return x * scale


def varargs(*xs, **kw):
    return [len(xs), sorted(kw)]


# ---- containers --------------------------------------------------------------------------------------------------
def make_list():
    return [1, 2.5, "three", None, True]


def make_tuple():
    return (1, 2.5)


def make_dict():
    return {"a": 1, "b": [1, 2, 3], "c": {"d": "e"}}


def nested():
    return {"rows": [(1, "x"), (2, "y")], "empty_list": [], "empty_dict": {}, "t": ()}


def dict_int_keys():
    return {1: "a", 2.5: "b", True: "c"}


def make_set():
    return {3, 1, 2}


def make_range():
    return range(5)


def array_module():
    return [array.array("d", [1.5, 2.5]), array.array("q", [1, 2, 3])]


def bytes_value():
    return b"bytes \xff ok"


@dataclasses.dataclass
class Point:
    x: float
    y: float


def make_dataclass():
    return Point(1.5, 2.5)


def decimal_value():
    return decimal.Decimal("1.25")


def temporal():
    return [datetime.datetime(2024, 3, 15, 9, 30, tzinfo=datetime.timezone.utc),
            datetime.date(2024, 3, 15), datetime.time(9, 30), datetime.timedelta(seconds=90),
            np.datetime64("2024-03-15T09:30:00")]


def np_scalars():
    return [np.float64(1.5), np.float32(2.5), np.int64(7), np.uint8(200), np.bool_(True), np.str_("s")]


# ---- numpy -------------------------------------------------------------------------------------------------------
def arange_f(n):
    return np.arange(n, dtype=np.float64)


def arange_f32(n):
    return np.arange(n, dtype=np.float32)


def arange_i(n):
    return np.arange(n, dtype=np.int64)


def small_ints():
    return np.array([1, 2, 3], dtype=np.int32)


def bools(n):
    return (np.arange(n) % 2) == 0


def text_array():
    return np.array(["a", "bb", "é"])


def matrix(r, c):
    return np.arange(r * c, dtype=np.float64).reshape(r, c)


def non_contiguous():
    return np.arange(10.0)[::2]


def datetime_array():
    return np.array(["2024-01-01", "2024-01-02"], dtype="datetime64[D]")


def scale(xs, k):
    return xs * k


def total(xs):
    return float(np.sum(xs))


def mean_of(xs):
    return float(np.mean(xs))


def cumsum(xs):
    return np.cumsum(xs)


def big_sum(xs):
    return float(xs.sum())


def returns_ndim0():
    return np.array(5.0)


def float_list(n):
    return [float(i) for i in range(n)]


# ---- tables ------------------------------------------------------------------------------------------------------
def table_value():
    return scrub_value.Table({"price": [1.5, 2.5, 3.5], "qty": [1, 2, 3], "tag": ["a", "b", "c"],
                              "ok": [True, False, True], "ts": [1_000, 2_000, 3_000]}, name="t", time=["ts"])


def arrow_table():
    return pa.table({"x": pa.array([1.0, 2.0, None]), "n": pa.array([1, None, 3]), "s": pa.array(["p", None, "q"]),
                     "b": pa.array([True, None, False]),
                     "t": pa.array([1_700_000_000_000, 1_700_000_001_000, None], type=pa.timestamp("ms"))})


def table_summary(t):
    """What a table argument looks like once it reaches python (depends on --tables-as)."""
    if isinstance(t, dict):
        return {k: (type(v).__name__ + ":" + (str(v.dtype) if hasattr(v, "dtype") else "list")) for k, v in t.items()}
    return {"type": type(t).__name__}


def column_sum(t, name):
    return float(np.sum(t[name]))


def rows_to_table():
    return scrub_value.Table({"a": np.array([1, 2, 3]), "b": ["x", "y", "z"]})


def ragged_table():
    return scrub_value.Table({"a": [1, 2, 3], "b": [1, 2]})


# ---- errors ------------------------------------------------------------------------------------------------------
def boom():
    raise ValueError("boom from helper")


def _inner(x):
    return 1 / x


def deep_boom():
    return _inner(0)


def raise_oserror():
    open("definitely/not/here.txt")


def bad_return():
    return object()


def bad_nested():
    return [1, 2, {"k": object()}]


def gen():
    yield 1
    yield 2


def returns_generator():
    return (i for i in range(3))


def exits():
    sys.exit(3)


def module_return():
    return types


def complex_return():
    return 1 + 2j


# ---- output noise ------------------------------------------------------------------------------------------------
def noisy(n):
    for i in range(n):
        print("line", i)
    print("to stderr", file=sys.stderr)
    sys.stdout.write("partial")
    sys.stdout.flush()
    return n


# ---- state and dotted names --------------------------------------------------------------------------------------
_counter = 0


def bump():
    global _counter
    _counter += 1
    return _counter


class Model:
    def __init__(self, k):
        self.k = k

    def predict(self, x):
        return x * self.k


model = Model(3.0)
stats = types.SimpleNamespace(double=lambda x: x * 2, nested=types.SimpleNamespace(inc=lambda x: x + 1))
not_callable = 5


def version():
    return 1


# ---- process-level behaviour -------------------------------------------------------------------------------------
def sleep_for(seconds):
    import time
    time.sleep(seconds)
    return seconds


def hard_exit(code):
    import os
    os._exit(int(code))


def table_rows(t):
    """First column length of a table argument."""
    first = next(iter(t.values()))
    return len(first)
