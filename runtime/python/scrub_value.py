"""Scrub `Value` binary encoding, Python side.

The authoritative layout is documented at the top of runtime/include/scrub/value.hpp. This module implements the
same encoding: `encode(obj)` turns a Python object into bytes, `decode(data)` turns bytes back into Python objects.

Mapping Python -> Scrub (what a helper function may return):

    None                      none
    bool / int / float / str  bool / int (int64 range, otherwise float) / float / text
    list                      list         tuple (also namedtuple)   tuple (list with the tuple flag)
    set / frozenset           list (sorted when the items are orderable)
    dict                      record (keys must be text; int/float/bool keys are converted with str())
    range, array.array        list of int / list of float (by typecode)
    bytes / bytearray         text (UTF-8, undecodable bytes replaced)
    numpy 1-D float/int/bool  list of float / list of int / list of bool (typed blocks; float32 is widened)
    numpy 1-D str             list of text            numpy 2-D (or more)  list of arrays (one per row)
    numpy scalars             the matching scalar
    datetime / date / np.datetime64 / timedelta
                              int (nanoseconds since the Unix epoch; a datetime.time is ns since midnight).
                              They are only marked as `time` inside tables (pandas / pyarrow / Table columns).
    Decimal, Fraction         float
    dataclass instance        record of its fields
    pyarrow Table / RecordBatch, pandas DataFrame, scrub_value.Table
                              table (columns: float, int, bool, text, time). Nulls: floats and ints become nan
                              (ints with nulls turn into float columns), text becomes "", bool becomes false.
                              The pandas index is not transferred.
    pandas Series / pyarrow Array   list (typed like the numpy case)

Anything else raises ScrubEncodeError: "cannot convert <type> returned by <fn>; return a number, text, list, dict,
array or table".

Mapping Scrub -> Python (arguments): none->None, bool, int, float, text->str, list->list (tuple flag -> tuple),
record->dict, list of float/int/bool->numpy array (plain list when numpy is missing), list of text->list of str,
table->depends on `tables_as`:

    "dict"   dict of column name -> numpy array (list for text); time columns are int64 nanoseconds
    "numpy"  same, but time columns are datetime64[ns] and text columns are object arrays
    "pandas" a pandas DataFrame (datetime64[ns] time columns) when pandas is installed, otherwise like "dict"

Set SCRUB_NO_NUMPY=1 to run without numpy (used by the tests to exercise the fallback paths).
"""
import array
import datetime
import decimal
import fractions
import numbers
import os
import struct
import sys

try:
    if os.environ.get("SCRUB_NO_NUMPY"):
        raise ImportError("numpy disabled by SCRUB_NO_NUMPY")
    import numpy as np
except Exception:  # numpy is optional
    np = None

if sys.byteorder != "little":  # the wire format is little-endian and raw blocks are copied as is
    raise ImportError("scrub_value requires a little-endian host")

__all__ = ["encode", "encode_parts", "decode", "Table", "ScrubEncodeError", "ScrubDecodeError", "TAGS"]

TAGS = {"null": 0, "bool": 1, "int": 2, "float": 3, "text": 4, "list": 5, "record": 6, "f64_array": 7,
        "i64_array": 8, "text_array": 9, "table": 10, "bool_array": 11}

# table column dtype codes
_DT_I64, _DT_F64, _DT_BOOL, _DT_TIME, _DT_TEXT = 0, 1, 2, 3, 4

_U32 = struct.Struct("<I")
_I64 = struct.Struct("<q")
_F64 = struct.Struct("<d")
_INT_MIN, _INT_MAX = -(1 << 63), (1 << 63) - 1
_BIG = 1 << 16  # raw blocks at least this large are passed through without copying
_MAX_DEPTH = 100
_EPOCH = datetime.datetime(1970, 1, 1, tzinfo=datetime.timezone.utc)


class ScrubEncodeError(TypeError):
    """A Python object cannot be represented as a Scrub value."""


class ScrubDecodeError(ValueError):
    """Corrupt or truncated value data."""


class _Unsupported(Exception):
    def __init__(self, obj, why=None):
        super().__init__()
        self.obj = obj
        self.why = why
        self.path = []  # innermost first


# ---------------------------------------------------------------------------------------------------------------------
# encoding
# ---------------------------------------------------------------------------------------------------------------------
class _Out:
    """Collects output: small pieces go into one bytearray, big raw blocks stay separate memoryviews."""

    __slots__ = ("parts", "buf")

    def __init__(self):
        self.parts = []
        self.buf = bytearray()

    def raw(self, block):
        """Append a bytes-like block (memoryview, bytes)."""
        if len(block) >= _BIG:
            if self.buf:
                self.parts.append(bytes(self.buf))
                self.buf = bytearray()
            self.parts.append(block)
        else:
            self.buf += block

    def finish(self):
        if self.buf:
            self.parts.append(bytes(self.buf))
            self.buf = bytearray()
        return self.parts


def _u32(n):
    if n > 0xFFFFFFFF:
        raise _Unsupported(None, "too large to send (more than 4 GiB)")
    return _U32.pack(n)


def _enc_none(out, o, d):
    out.buf.append(0)


def _enc_bool(out, o, d):
    out.buf += b"\x01\x01" if o else b"\x01\x00"


def _enc_int(out, o, d):
    if _INT_MIN <= o <= _INT_MAX:
        out.buf += b"\x02" + _I64.pack(o)
    else:
        try:
            f = float(o)
        except OverflowError:
            raise _Unsupported(o, "integer too large")
        out.buf += b"\x03" + _F64.pack(f)


def _enc_float(out, o, d):
    out.buf += b"\x03" + _F64.pack(o)


def _enc_str(out, o, d):
    b = o.encode("utf-8", "replace")
    out.buf += b"\x04" + _u32(len(b))
    out.raw(b)


def _enc_bytes(out, o, d):
    _enc_str(out, bytes(o).decode("utf-8", "replace"), d)


def _enc_seq(out, o, d, tup):
    if d > _MAX_DEPTH:
        raise _Unsupported(o, "nesting too deep or circular")
    out.buf += b"\x05" + (b"\x01" if tup else b"\x00") + _u32(len(o))
    i = 0
    try:
        for i, e in enumerate(o):
            _enc(out, e, d + 1)
    except _Unsupported as ex:
        ex.path.append(i)
        raise


def _enc_list(out, o, d):
    _enc_seq(out, o, d, False)


def _enc_tuple(out, o, d):
    _enc_seq(out, o, d, True)


def _enc_set(out, o, d):
    try:
        items = sorted(o)
    except TypeError:
        items = list(o)
    _enc_seq(out, items, d, False)


def _key_text(k):
    if isinstance(k, str):
        return k
    if isinstance(k, (bool, int, float)) or (np is not None and isinstance(k, np.generic)):
        return str(k)
    raise _Unsupported(k, "dict keys must be text or numbers")


def _enc_dict(out, o, d):
    if d > _MAX_DEPTH:
        raise _Unsupported(o, "nesting too deep or circular")
    out.buf += b"\x06" + _u32(len(o))
    k = None
    try:
        for k, v in o.items():
            kb = _key_text(k).encode("utf-8", "replace")
            out.buf += _u32(len(kb))
            out.buf += kb
            _enc(out, v, d + 1)
    except _Unsupported as ex:
        ex.path.append(k if isinstance(k, str) else str(k))
        raise


_DISPATCH = {
    type(None): _enc_none,
    bool: _enc_bool,
    int: _enc_int,
    float: _enc_float,
    str: _enc_str,
    bytes: _enc_bytes,
    bytearray: _enc_bytes,
    list: _enc_list,
    tuple: _enc_tuple,
    dict: _enc_dict,
    set: _enc_set,
    frozenset: _enc_set,
}


def _raw_view(arr):
    """Bytes-like view of a C-contiguous numpy array (copy only for small arrays)."""
    if arr.nbytes >= _BIG:
        return memoryview(arr.reshape(-1).view(np.uint8))
    return arr.tobytes()


def _enc_array1d(out, a, d):
    """1-D numpy array -> typed block."""
    k = a.dtype.kind
    n = a.shape[0]
    if k == "f":
        arr = np.ascontiguousarray(a, dtype="<f8")
        out.buf += b"\x07" + _u32(n)
        out.raw(_raw_view(arr))
    elif k in "iu":
        if k == "u" and a.dtype.itemsize == 8 and n and int(a.max()) > _INT_MAX:
            arr = np.ascontiguousarray(a, dtype="<f8")  # beyond int64: keep the magnitude, lose the exactness
            out.buf += b"\x07" + _u32(n)
        else:
            arr = np.ascontiguousarray(a, dtype="<i8")
            out.buf += b"\x08" + _u32(n)
        out.raw(_raw_view(arr))
    elif k == "b":
        arr = np.ascontiguousarray(a, dtype=np.uint8)
        out.buf += b"\x0b" + _u32(n)
        out.raw(_raw_view(arr))
    elif k in "US":
        items = a.tolist()
        _enc_text_array(out, [x.decode("utf-8", "replace") if isinstance(x, bytes) else x for x in items])
    elif k in "Mm":
        unit = "datetime64[ns]" if k == "M" else "timedelta64[ns]"
        arr = np.ascontiguousarray(a.astype(unit).astype("<i8"))
        out.buf += b"\x08" + _u32(n)
        out.raw(_raw_view(arr))
    elif k == "O":
        _enc_seq(out, a.tolist(), d, False)
    else:
        raise _Unsupported(a, "arrays of %s are not supported" % a.dtype)


def _enc_text_array(out, items):
    bs = [s.encode("utf-8", "replace") for s in items]
    out.buf += b"\x09" + _u32(len(bs)) + _u32(sum(len(b) for b in bs))
    out.buf += struct.pack("<%dI" % len(bs), *[len(b) for b in bs]) if bs else b""
    data = b"".join(bs)
    out.raw(data)


def _enc_ndarray(out, a, d):
    if d > _MAX_DEPTH:
        raise _Unsupported(a, "nesting too deep or circular")
    if a.ndim == 0:
        _enc_np_scalar(out, a[()], d)
    elif a.ndim == 1:
        _enc_array1d(out, a, d)
    else:  # one entry per row
        out.buf += b"\x05\x00" + _u32(a.shape[0])
        for i in range(a.shape[0]):
            _enc_ndarray(out, a[i], d + 1)


def _enc_np_scalar(out, x, d):
    k = x.dtype.kind
    if k == "f":
        _enc_float(out, float(x), d)
    elif k in "iu":
        _enc_int(out, int(x), d)
    elif k == "b":
        _enc_bool(out, bool(x), d)
    elif k in "US":
        _enc_str(out, str(x) if k == "U" else bytes(x).decode("utf-8", "replace"), d)
    elif k == "M":
        _enc_int(out, int(x.astype("datetime64[ns]").astype("int64")), d)
    elif k == "m":
        _enc_int(out, int(x.astype("timedelta64[ns]").astype("int64")), d)
    else:
        raise _Unsupported(x, "%s values are not supported" % x.dtype)


def _ns_of_datetime(dt):
    if dt.tzinfo is None:
        dt = dt.replace(tzinfo=datetime.timezone.utc)
    delta = dt - _EPOCH
    return (delta.days * 86400 + delta.seconds) * 1_000_000_000 + delta.microseconds * 1000


def _ns_of_timedelta(td):
    return (td.days * 86400 + td.seconds) * 1_000_000_000 + td.microseconds * 1000


def _ns_of_temporal(o):
    if isinstance(o, datetime.datetime):
        return _ns_of_datetime(o)
    if isinstance(o, datetime.date):
        return _ns_of_datetime(datetime.datetime(o.year, o.month, o.day))
    if isinstance(o, datetime.time):
        return ((o.hour * 60 + o.minute) * 60 + o.second) * 1_000_000_000 + o.microsecond * 1000
    return _ns_of_timedelta(o)


# --- tables ----------------------------------------------------------------------------------------------------------
class Table:
    """A table result without pandas: Table({"price": [1.5, 2.5], "tag": ["a", "b"]}, name="t", time=["ts"]).

    Columns may be lists, tuples, array.array or numpy arrays. Names listed in `time` are marked as time columns
    (their values must be integer nanoseconds since the epoch, datetime objects or datetime64 values)."""

    def __init__(self, columns, name="", time=()):
        self.columns = dict(columns)
        self.name = name
        self.time = set(time)


class _Col:
    """One encoded table column: dtype code + payload (numpy array, bytes-like or list of str)."""

    __slots__ = ("name", "dtype", "data")

    def __init__(self, name, dtype, data):
        self.name, self.dtype, self.data = name, dtype, data


def _col_numpy(name, a, as_time=False):
    k = a.dtype.kind
    if k == "f":
        return _Col(name, _DT_F64, np.ascontiguousarray(a, dtype="<f8")) if not as_time else _col_time_ints(name, a)
    if k in "iu":
        if k == "u" and a.dtype.itemsize == 8 and a.size and int(a.max()) > _INT_MAX:
            return _Col(name, _DT_F64, np.ascontiguousarray(a, dtype="<f8"))
        return _Col(name, _DT_TIME if as_time else _DT_I64, np.ascontiguousarray(a, dtype="<i8"))
    if k == "b":
        return _Col(name, _DT_BOOL, np.ascontiguousarray(a, dtype=np.uint8))
    if k == "M":
        return _Col(name, _DT_TIME, np.ascontiguousarray(a.astype("datetime64[ns]").astype("<i8")))
    if k == "m":
        return _Col(name, _DT_I64, np.ascontiguousarray(a.astype("timedelta64[ns]").astype("<i8")))
    if k in "US":
        return _Col(name, _DT_TEXT, [x.decode("utf-8", "replace") if isinstance(x, bytes) else x for x in a.tolist()])
    if k == "O":
        return _col_list(name, a.tolist(), as_time)
    raise _Unsupported(a, "column '%s' of type %s is not supported" % (name, a.dtype))


def _col_time_ints(name, a):
    return _Col(name, _DT_TIME, np.ascontiguousarray(np.nan_to_num(a, nan=0.0).astype("<i8")))


def _col_list(name, lst, as_time=False):
    """Infer a column from a python sequence."""
    if as_time:
        out = []
        for x in lst:
            if x is None:
                out.append(_INT_MIN)
            elif isinstance(x, (datetime.datetime, datetime.date)):
                out.append(_ns_of_temporal(x))
            elif np is not None and isinstance(x, np.datetime64):
                out.append(int(x.astype("datetime64[ns]").astype("int64")))
            else:
                out.append(int(x))
        return _make_i64(name, _DT_TIME, out)
    kinds = set()
    for x in lst:
        if x is None:
            continue
        if isinstance(x, bool) or (np is not None and isinstance(x, np.bool_)):
            kinds.add("b")
        elif isinstance(x, numbers.Integral):
            kinds.add("i")
        elif isinstance(x, (float, numbers.Real, decimal.Decimal)):
            kinds.add("f")
        elif isinstance(x, str):
            kinds.add("s")
        elif isinstance(x, (datetime.datetime, datetime.date)) or (np is not None and isinstance(x, np.datetime64)):
            kinds.add("t")
        else:
            raise _Unsupported(x, "column '%s' holds a %s" % (name, type(x).__name__))
    if kinds == {"s", "f"} and all(isinstance(x, float) and x != x for x in lst if not isinstance(x, (str, type(None)))):
        lst = ["" if (x is None or not isinstance(x, str)) else x for x in lst]  # pandas marks missing text as nan
        kinds = {"s"}
    has_none = any(x is None for x in lst)
    if not kinds:
        return _Col(name, _DT_F64, _f64_data([float("nan")] * len(lst)))
    if len(kinds) == 1:
        (k,) = kinds
        if k == "b":
            return _Col(name, _DT_BOOL, bytes(1 if x else 0 for x in lst))
        if k == "i" and not has_none:
            if all(_INT_MIN <= x <= _INT_MAX for x in lst):
                return _make_i64(name, _DT_I64, [int(x) for x in lst])
            return _Col(name, _DT_F64, _f64_data([float(x) for x in lst]))
        if k in "if":
            return _Col(name, _DT_F64, _f64_data([float("nan") if x is None else float(x) for x in lst]))
        if k == "s":
            return _Col(name, _DT_TEXT, ["" if x is None else x for x in lst])
        if k == "t":
            return _col_list(name, lst, True)
    elif kinds <= {"i", "f"}:
        return _Col(name, _DT_F64, _f64_data([float("nan") if x is None else float(x) for x in lst]))
    raise _Unsupported(lst, "column '%s' mixes types (%s)" % (name, ", ".join(sorted(kinds))))


def _f64_data(values):
    return array.array("d", values).tobytes()


def _make_i64(name, dt, values):
    return _Col(name, dt, array.array("q", values).tobytes())


def _col_any(name, seq, as_time=False):
    if np is not None and isinstance(seq, np.ndarray):
        if seq.ndim != 1:
            raise _Unsupported(seq, "column '%s' must be one-dimensional" % name)
        return _col_numpy(name, seq, as_time)
    if isinstance(seq, array.array):
        if seq.typecode in "fd":
            return _Col(name, _DT_F64, array.array("d", seq).tobytes())
        return _Col(name, _DT_TIME if as_time else _DT_I64, array.array("q", seq).tobytes())
    if isinstance(seq, range):
        return _make_i64(name, _DT_TIME if as_time else _DT_I64, list(seq))
    if isinstance(seq, (list, tuple)):
        return _col_list(name, seq, as_time)
    if np is not None and hasattr(seq, "to_numpy"):  # pandas Series and friends
        return _col_numpy(name, _series_numpy(seq), as_time)
    raise _Unsupported(seq, "column '%s' is a %s; use a list or array" % (name, type(seq).__name__))


def _col_len(c):
    if c.dtype in (_DT_I64, _DT_F64, _DT_TIME):
        return c.data.shape[0] if (np is not None and isinstance(c.data, np.ndarray)) else len(c.data) // 8
    return len(c.data)


def _enc_table(out, name, cols, nrows=None):
    lens = [_col_len(c) for c in cols]
    if len(set(lens)) > 1:
        raise _Unsupported(None, "table columns have different lengths: %s" % ", ".join(
            "%s=%d" % (c.name, n) for c, n in zip(cols, lens)))
    rows = lens[0] if lens else (nrows or 0)
    nb = name.encode("utf-8", "replace")
    out.buf += b"\x0a" + _u32(len(nb)) + nb + _u32(rows) + _u32(len(cols))
    for c in cols:
        cb = str(c.name).encode("utf-8", "replace")
        out.buf += _u32(len(cb)) + cb + bytes((c.dtype,))
        if c.dtype == _DT_TEXT:
            bs = [s.encode("utf-8", "replace") for s in c.data]
            out.buf += _u32(sum(len(b) for b in bs))
            if bs:
                out.buf += struct.pack("<%dI" % len(bs), *[len(b) for b in bs])
            out.raw(b"".join(bs))
        elif np is not None and isinstance(c.data, np.ndarray):
            out.raw(_raw_view(c.data))
        else:
            out.raw(c.data)


def _enc_scrub_table(out, t, d):
    cols = [_col_any(str(k), v, k in t.time) for k, v in t.columns.items()]
    _enc_table(out, t.name, cols)


def _series_numpy(s):
    """pandas Series -> numpy array. Nullable extension dtypes: ints without NA stay int64, with NA become float64."""
    try:
        kind = s.dtype.kind  # numpy dtypes and pandas extension dtypes both have .kind
    except Exception:
        kind = "O"
    try:
        if kind in "iuf" and not isinstance(s.dtype, np.dtype):  # Int64, Float64, ... extension types
            if kind == "f" or s.isna().any():
                return s.to_numpy(dtype="float64", na_value=np.nan)
            return s.to_numpy(dtype="int64")
        if kind == "b" and not isinstance(s.dtype, np.dtype):
            return s.fillna(False).to_numpy(dtype="bool")
        return s.to_numpy()
    except Exception:
        return np.asarray(s)


def _enc_pandas(out, obj, pd, d):
    if isinstance(obj, pd.DataFrame):
        cols = [_col_numpy(str(c), _series_numpy(obj[c])) for c in obj.columns]
        _enc_table(out, "", cols, nrows=len(obj))
    else:  # Series
        _enc_ndarray(out, _series_numpy(obj), d)


def _arrow_column(pa, name, col):
    t = col.type
    ty = pa.types
    if ty.is_dictionary(t):
        col = col.cast(t.value_type)
        t = col.type
    if ty.is_floating(t) or ty.is_integer(t):
        a = col.to_numpy()
        if a.dtype.kind == "O":
            a = col.cast(pa.float64()).to_numpy()
        return _col_numpy(name, a)
    if ty.is_boolean(t):
        return _col_numpy(name, col.fill_null(False).to_numpy())
    if ty.is_string(t) or ty.is_large_string(t):
        return _Col(name, _DT_TEXT, ["" if x is None else x for x in col.to_pylist()])
    if ty.is_timestamp(t) or ty.is_date(t):
        try:
            ns = col.cast(pa.timestamp("ns"))
        except Exception:
            raise _Unsupported(col, "column '%s' of type %s does not fit in nanoseconds" % (name, t))
        a = ns.to_numpy(zero_copy_only=False) if hasattr(ns, "to_numpy") else ns.to_pandas().to_numpy()
        return _Col(name, _DT_TIME, np.ascontiguousarray(a.astype("datetime64[ns]").astype("<i8")))
    if ty.is_decimal(t):
        return _col_numpy(name, col.cast(pa.float64()).to_numpy())
    raise _Unsupported(col, "column '%s' of type %s is not supported" % (name, t))


def _enc_arrow(out, obj, pa, d):
    if isinstance(obj, (pa.Array, pa.ChunkedArray)):
        t = obj.type
        ty = pa.types
        if ty.is_string(t) or ty.is_large_string(t):
            _enc_text_array(out, ["" if x is None else x for x in obj.to_pylist()])
            return
        col = _arrow_column(pa, "", obj)
        _enc_table_col_as_array(out, col)
        return
    if isinstance(obj, pa.RecordBatch):
        obj = pa.Table.from_batches([obj])
    cols = [_arrow_column(pa, str(n), obj.column(i)) for i, n in enumerate(obj.column_names)]
    _enc_table(out, "", cols, nrows=obj.num_rows)


def _enc_table_col_as_array(out, c):
    n = _col_len(c)
    if c.dtype == _DT_F64:
        out.buf += b"\x07" + _u32(n)
    elif c.dtype in (_DT_I64, _DT_TIME):
        out.buf += b"\x08" + _u32(n)
    elif c.dtype == _DT_BOOL:
        out.buf += b"\x0b" + _u32(n)
    else:
        _enc_text_array(out, c.data)
        return
    out.raw(_raw_view(c.data) if (np is not None and isinstance(c.data, np.ndarray)) else c.data)


def _enc_arraymod(out, o, d):
    if o.typecode in "fd":
        out.buf += b"\x07" + _u32(len(o))
        out.raw(array.array("d", o).tobytes())
    elif o.typecode == "u":
        _enc_str(out, o.tounicode(), d)
    elif o.typecode == "Q" and o and max(o) > _INT_MAX:
        out.buf += b"\x07" + _u32(len(o))
        out.raw(array.array("d", [float(x) for x in o]).tobytes())
    else:
        out.buf += b"\x08" + _u32(len(o))
        out.raw(array.array("q", o).tobytes())


def _enc_other(out, o, d):
    # numpy
    if np is not None:
        if isinstance(o, np.ndarray):
            return _enc_ndarray(out, o, d)
        if isinstance(o, np.generic):
            return _enc_np_scalar(out, o, d)
    # subclasses of the builtin types (IntEnum, namedtuple, Counter, np.float64, np.str_ ...)
    if isinstance(o, bool):
        return _enc_bool(out, o, d)
    if isinstance(o, int):
        return _enc_int(out, int(o), d)
    if isinstance(o, float):
        return _enc_float(out, float(o), d)
    if isinstance(o, str):
        return _enc_str(out, str.__str__(o), d)
    if isinstance(o, (bytes, bytearray, memoryview)):
        return _enc_bytes(out, o, d)
    if isinstance(o, dict):
        return _enc_dict(out, o, d)
    if isinstance(o, tuple):
        return _enc_seq(out, o, d, True)
    if isinstance(o, list):
        return _enc_seq(out, o, d, False)
    if isinstance(o, (set, frozenset)):
        return _enc_set(out, o, d)
    if isinstance(o, range):
        out.buf += b"\x08" + _u32(len(o))
        out.raw(array.array("q", o).tobytes())
        return
    if isinstance(o, array.array):
        return _enc_arraymod(out, o, d)
    if isinstance(o, (datetime.datetime, datetime.date, datetime.time, datetime.timedelta)):
        return _enc_int(out, _ns_of_temporal(o), d)
    if isinstance(o, (decimal.Decimal, fractions.Fraction)):
        return _enc_float(out, float(o), d)
    if isinstance(o, Table):
        return _enc_scrub_table(out, o, d)
    # optional libraries: only looked at when the helper already imported them
    pa = sys.modules.get("pyarrow")
    if pa is not None and isinstance(o, (pa.Table, pa.RecordBatch, pa.Array, pa.ChunkedArray)):
        return _enc_arrow(out, o, pa, d)
    pd = sys.modules.get("pandas")
    if pd is not None and isinstance(o, (pd.DataFrame, pd.Series)):
        return _enc_pandas(out, o, pd, d)
    if isinstance(o, numbers.Integral):
        return _enc_int(out, int(o), d)
    if isinstance(o, numbers.Real):
        return _enc_float(out, float(o), d)
    if hasattr(o, "__dataclass_fields__") and not isinstance(o, type):
        return _enc_dict(out, {f: getattr(o, f) for f in o.__dataclass_fields__}, d)
    raise _Unsupported(o)


def _enc(out, o, d):
    f = _DISPATCH.get(type(o))
    if f is not None:
        return f(out, o, d)
    return _enc_other(out, o, d)


def _path_text(path):
    s = ""
    for p in reversed(path):
        s += "[%d]" % p if isinstance(p, int) else "[%r]" % p
    return s


def encode_parts(obj, what="python"):
    """Encode to a list of bytes-like blocks (large numpy blocks are not copied). `what` names the function for errors."""
    out = _Out()
    try:
        _enc(out, obj, 0)
    except _Unsupported as ex:
        o = ex.obj
        tname = type(o).__name__
        where = _path_text(ex.path)
        msg = "cannot convert %s returned by %s; return a number, text, list, dict, array or table" % (tname, what)
        if ex.why:
            msg += " (%s)" % ex.why
        if where:
            msg += " [at result%s]" % where
        if tname in ("generator", "map", "filter", "zip", "enumerate", "reversed", "dict_keys", "dict_values",
                     "dict_items", "range_iterator", "list_iterator"):
            msg += ". Wrap it in list(...)"
        raise ScrubEncodeError(msg) from None
    except RecursionError:
        raise ScrubEncodeError("cannot convert a value returned by %s: nesting too deep or circular" % what) from None
    return out.finish()


def encode(obj, what="python"):
    """Python object -> bytes."""
    parts = encode_parts(obj, what)
    return parts[0] if len(parts) == 1 and isinstance(parts[0], bytes) else b"".join(parts)


# ---------------------------------------------------------------------------------------------------------------------
# decoding
# ---------------------------------------------------------------------------------------------------------------------
_pandas_mod = None


def _get_pandas():
    global _pandas_mod
    if _pandas_mod is None:
        try:
            import pandas  # noqa: optional

            _pandas_mod = pandas
        except Exception:
            _pandas_mod = False
    return _pandas_mod or None


class _Dec:
    __slots__ = ("mv", "pos", "mode", "n")

    def __init__(self, data, mode):
        self.mv = data if isinstance(data, memoryview) else memoryview(data)
        if self.mv.format != "B" or self.mv.ndim != 1:
            self.mv = self.mv.cast("B")
        self.n = len(self.mv)
        self.pos = 0
        self.mode = mode

    def _fail(self, what):
        raise ScrubDecodeError("corrupt value data: truncated %s at byte %d" % (what, self.pos))

    def u32(self, what="length"):
        p = self.pos
        if p + 4 > self.n:
            self._fail(what)
        self.pos = p + 4
        return _U32.unpack_from(self.mv, p)[0]

    def take(self, n, what):
        p = self.pos
        if p + n > self.n:
            self._fail(what)
        self.pos = p + n
        return self.mv[p:p + n]

    def text(self, what="text"):
        n = self.u32()
        return str(self.take(n, what), "utf-8", "replace")

    def value(self, depth=0):
        if depth > 256:
            raise ScrubDecodeError("corrupt value data: nesting deeper than 256 levels")
        p = self.pos
        if p >= self.n:
            self._fail("value")
        tag = self.mv[p]
        self.pos = p + 1
        if tag == 2:
            return _I64.unpack(self.take(8, "int"))[0]
        if tag == 3:
            return _F64.unpack(self.take(8, "float"))[0]
        if tag == 4:
            return self.text()
        if tag == 0:
            return None
        if tag == 1:
            return self.take(1, "bool")[0] != 0
        if tag == 5:
            tup = self.take(1, "tuple flag")[0] != 0
            n = self.u32("count")
            if n > self.n - self.pos:
                raise ScrubDecodeError("corrupt value data: list claims %d items but only %d bytes remain" % (n, self.n - self.pos))
            items = [self.value(depth + 1) for _ in range(n)]
            return tuple(items) if tup else items
        if tag == 6:
            n = self.u32("count")
            if n * 5 > self.n - self.pos:
                raise ScrubDecodeError("corrupt value data: record claims %d fields but only %d bytes remain" % (n, self.n - self.pos))
            rec = {}
            for _ in range(n):
                k = self.text("field name")
                rec[k] = self.value(depth + 1)
            return rec
        if tag == 7:
            n = self.u32("count")
            return self._f64s(self.take(n * 8, "float array"), n)
        if tag == 8:
            n = self.u32("count")
            return self._i64s(self.take(n * 8, "int array"), n)
        if tag == 11:
            n = self.u32("count")
            return self._bools(self.take(n, "bool array"), n)
        if tag == 9:
            n = self.u32("count")
            return self._text_block(n, "text array")
        if tag == 10:
            return self._table()
        raise ScrubDecodeError("corrupt value data: unknown tag %d at byte %d" % (tag, p))

    # typed blocks -> python
    @staticmethod
    def _f64s(buf, n):
        if np is not None:
            return np.frombuffer(buf, dtype="<f8", count=n).copy()
        a = array.array("d")
        a.frombytes(buf)
        return a.tolist()

    @staticmethod
    def _i64s(buf, n):
        if np is not None:
            return np.frombuffer(buf, dtype="<i8", count=n).copy()
        a = array.array("q")
        a.frombytes(buf)
        return a.tolist()

    @staticmethod
    def _bools(buf, n):
        if np is not None:
            return np.frombuffer(buf, dtype=np.uint8, count=n).astype(np.bool_)
        return [b != 0 for b in bytes(buf)]

    def _text_block(self, n, what):
        total = self.u32("text total")
        lens_raw = self.take(n * 4, what)
        lens = struct.unpack("<%dI" % n, lens_raw) if n else ()
        if sum(lens) != total:
            raise ScrubDecodeError("corrupt value data: %s lengths add up to %d bytes but the block says %d" % (what, sum(lens), total))
        data = self.take(total, what)
        out = []
        pos = 0
        for ln in lens:
            out.append(str(data[pos:pos + ln], "utf-8", "replace"))
            pos += ln
        return out

    def _table(self):
        name = self.text("table name")
        rows = self.u32("rows")
        ncols = self.u32("column count")
        cols = []
        for _ in range(ncols):
            cname = self.text("column name")
            dt = self.take(1, "dtype")[0]
            if dt == _DT_I64 or dt == _DT_TIME:
                cols.append((cname, dt, self._i64s(self.take(rows * 8, "int column"), rows)))
            elif dt == _DT_F64:
                cols.append((cname, dt, self._f64s(self.take(rows * 8, "float column"), rows)))
            elif dt == _DT_BOOL:
                cols.append((cname, dt, self._bools(self.take(rows, "bool column"), rows)))
            elif dt == _DT_TEXT:
                cols.append((cname, dt, self._text_block(rows, "text column")))
            else:
                raise ScrubDecodeError("corrupt value data: unknown column type %d for column '%s'" % (dt, cname))
        return _make_table(self.mode, cols)


def _make_table(mode, cols):
    pd = _get_pandas() if mode == "pandas" else None
    use_dt = np is not None and mode in ("numpy", "pandas") and (mode == "numpy" or pd is not None)
    data = {}
    for cname, dt, col in cols:
        if dt == _DT_TIME and use_dt:
            col = col.view("datetime64[ns]")
        elif dt == _DT_TEXT and np is not None and mode == "numpy":
            arr = np.empty(len(col), dtype=object)
            arr[:] = col
            col = arr
        data[cname] = col
    if pd is not None:
        return pd.DataFrame(data)
    return data


def decode(data, tables_as="dict"):
    """bytes -> Python object. `tables_as` is "dict", "numpy" or "pandas" (see the module docstring)."""
    if tables_as not in ("dict", "numpy", "pandas"):
        raise ValueError("tables_as must be 'dict', 'numpy' or 'pandas', not %r" % (tables_as,))
    d = _Dec(data, tables_as)
    try:
        v = d.value()
    except struct.error:
        raise ScrubDecodeError("corrupt value data: truncated at byte %d" % d.pos) from None
    if d.pos != d.n:
        raise ScrubDecodeError("corrupt value data: %d trailing bytes" % (d.n - d.pos))
    return v
