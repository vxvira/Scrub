"""Scrub python worker: serves `use python` calls from compiled Scrub programs over loopback TCP.

    python scrub_worker.py [--port P] [--token T] [--path DIR ...] [--tables-as dict|numpy|pandas]
                           [--exit-on-stdin-eof]
    python scrub_worker.py --describe <file.py | module>        # prints JSON, no server

Protocol (docs/FORMATS.md section 10): frames are `u32 LE length` + a Value in the binary encoding of
scrub_value.py. The first frame must be `{op: "hello", token: ...}`. Requests are records:

    hello    {token}                        -> {protocol, python, numpy, pyarrow, pandas, pid}
    import   {alias, path | module}         -> {reloaded: bool, functions: [text]}
    call     {alias, fn, args, kwargs}      -> the function's result
    describe {alias | path | module}        -> list of {name, params, returns, ...}
    ping     {}                             -> "pong"
    shutdown {}                             -> "bye", then the worker exits

Responses are `{ok: true, value}` or `{ok: false, error, traceback}`. While a request runs, text the user code
prints is sent as `{log: text, stream: "out"|"err"}` frames before the response, so program output stays in order.
One connection is served at a time; further connections wait in the listen queue.
"""
import argparse
import ast
import hmac
import importlib
import importlib.util
import inspect
import json
import os
import socket
import sys
import threading
import time
import traceback

sys.dont_write_bytecode = True  # never litter the user's directories with __pycache__
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.append(HERE)

import scrub_value as sv  # noqa: E402

PROTOCOL = 1
_OK_HEAD = b"\x06\x02\x00\x00\x00\x02\x00\x00\x00ok\x01\x01\x05\x00\x00\x00value"  # record header up to the value
MAX_FRAME = 2 * 1024 * 1024 * 1024  # refuse absurd frames instead of exhausting memory

_real_stderr = sys.stderr


def _warn(msg):
    try:
        _real_stderr.write("scrub_worker: %s\n" % msg)
        _real_stderr.flush()
    except Exception:
        pass


# ---------------------------------------------------------------------------------------------------------------------
# type descriptions from annotations (describe mode)
# ---------------------------------------------------------------------------------------------------------------------
_FLOAT_NAMES = {"float", "float64", "float32", "float16", "floating", "double", "float_", "longdouble", "single",
                "Decimal"}
_INT_NAMES = {"int", "int64", "int32", "int16", "int8", "uint8", "uint16", "uint32", "uint64", "integer", "intp",
              "int_", "signedinteger", "unsignedinteger", "uint", "long"}
_BOOL_NAMES = {"bool", "bool_"}
_TEXT_NAMES = {"str", "str_", "bytes", "unicode_", "bytes_"}
_SEQ_BASES = {"list", "List", "Sequence", "MutableSequence", "Iterable", "Collection", "Iterator", "Generator", "set",
              "Set", "frozenset", "FrozenSet", "AbstractSet", "deque", "Deque"}
_ARRAY_BASES = {"ndarray", "NDArray", "Series", "ArrayLike", "array", "Index"}
_TABLE_NAMES = {"DataFrame", "Table", "RecordBatch", "LazyFrame"}
_UNION_BASES = {"Union"}


def _last_name(node):
    if isinstance(node, ast.Name):
        return node.id
    if isinstance(node, ast.Attribute):
        return node.attr
    return None


def _scalar_name(name):
    if name in _FLOAT_NAMES:
        return "float"
    if name in _INT_NAMES:
        return "int"
    if name in _BOOL_NAMES:
        return "bool"
    if name in _TEXT_NAMES:
        return "text"
    return None


def _dtype_from_slice(sl):
    """Element type of numpy.typing.NDArray[np.float64], np.ndarray[Any, np.dtype[np.int64]], ..."""
    for n in ast.walk(sl):
        name = n.id if isinstance(n, ast.Name) else n.attr if isinstance(n, ast.Attribute) else None
        if name is None:
            continue
        t = _scalar_name(name)
        if t:
            return t
    return "float"


def _flatten_union(node):
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.BitOr):
        return _flatten_union(node.left) + _flatten_union(node.right)
    return [node]


def _merge_union(nodes):
    kept = []
    for n in nodes:
        if isinstance(n, ast.Constant) and n.value is None:
            continue
        if _last_name(n) in ("NoneType",):
            continue
        kept.append(map_annotation(n))
    if not kept:
        return "any"
    if all(k == kept[0] for k in kept):
        return kept[0]
    if set(kept) <= {"int", "float"}:
        return "float"
    return "any"


def map_annotation(node):
    """AST annotation node -> Scrub type text ('float', 'list of int', '(float,int)', 'table', 'any')."""
    if node is None:
        return "any"
    if isinstance(node, ast.Constant):
        if isinstance(node.value, str):
            try:
                return map_annotation(ast.parse(node.value.strip(), mode="eval").body)
            except SyntaxError:
                return "any"
        return "any"
    if isinstance(node, ast.BinOp):
        return _merge_union(_flatten_union(node))
    if isinstance(node, (ast.Name, ast.Attribute)):
        name = _last_name(node)
        t = _scalar_name(name)
        if t:
            return t
        if name in _ARRAY_BASES:
            return "list of float"
        if name in _TABLE_NAMES:
            return "table"
        return "any"
    if isinstance(node, ast.Subscript):
        base = _last_name(node.value)
        sl = node.slice
        if base in ("Optional",):
            return map_annotation(sl)
        if base in _UNION_BASES:
            return _merge_union(sl.elts if isinstance(sl, ast.Tuple) else [sl])
        if base in ("Annotated", "Final", "ClassVar", "Required", "NotRequired", "ReadOnly"):
            inner = sl.elts[0] if isinstance(sl, ast.Tuple) and sl.elts else sl
            return map_annotation(inner)
        if base in _ARRAY_BASES:
            return "list of " + _dtype_from_slice(sl)
        if base in _SEQ_BASES:
            inner = sl.elts[0] if isinstance(sl, ast.Tuple) and sl.elts else sl
            e = map_annotation(inner)
            return "list of " + e if e in ("int", "float", "bool", "text") else "any"
        if base in ("tuple", "Tuple"):
            elts = sl.elts if isinstance(sl, ast.Tuple) else [sl]
            if len(elts) == 2 and isinstance(elts[1], ast.Constant) and elts[1].value is Ellipsis:
                e = map_annotation(elts[0])
                return "list of " + e if e in ("int", "float", "bool", "text") else "any"
            if len(elts) == 1 and isinstance(elts[0], ast.Tuple) and not elts[0].elts:  # Tuple[()]
                return "any"
            return "(" + ",".join(map_annotation(e) for e in elts) + ")"
        if base == "Literal":
            vals = [e.value for e in (sl.elts if isinstance(sl, ast.Tuple) else [sl]) if isinstance(e, ast.Constant)]
            if vals and all(isinstance(v, bool) for v in vals):
                return "bool"
            if vals and all(isinstance(v, int) and not isinstance(v, bool) for v in vals):
                return "int"
            if vals and all(isinstance(v, str) for v in vals):
                return "text"
            return "any"
        return "any"
    return "any"


def _unparse(node):
    try:
        return ast.unparse(node)
    except Exception:
        return None


def _has_yield(fn):
    """True if the function body yields (nested functions, lambdas and classes are not inspected)."""
    stack = list(fn.body)
    while stack:
        n = stack.pop()
        if isinstance(n, (ast.Yield, ast.YieldFrom)):
            return True
        if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef, ast.Lambda, ast.ClassDef)):
            continue
        stack.extend(ast.iter_child_nodes(n))
    return False


def _describe_def(node):
    a = node.args
    pos = list(a.posonlyargs) + list(a.args)
    n_def = len(a.defaults)
    params = []
    for i, arg in enumerate(pos):
        j = i - (len(pos) - n_def)
        params.append({
            "name": arg.arg,
            "type": map_annotation(arg.annotation),
            "annotation": _unparse(arg.annotation) if arg.annotation is not None else None,
            "default": _unparse(a.defaults[j]) if j >= 0 else None,
            "kind": "positional",
        })
    if a.vararg:
        params.append({"name": "*" + a.vararg.arg, "type": map_annotation(a.vararg.annotation),
                       "annotation": _unparse(a.vararg.annotation) if a.vararg.annotation is not None else None,
                       "default": None, "kind": "var_positional"})
    for arg, dflt in zip(a.kwonlyargs, a.kw_defaults):
        params.append({"name": arg.arg, "type": map_annotation(arg.annotation),
                       "annotation": _unparse(arg.annotation) if arg.annotation is not None else None,
                       "default": _unparse(dflt) if dflt is not None else None, "kind": "keyword_only"})
    if a.kwarg:
        params.append({"name": "**" + a.kwarg.arg, "type": map_annotation(a.kwarg.annotation),
                       "annotation": _unparse(a.kwarg.annotation) if a.kwarg.annotation is not None else None,
                       "default": None, "kind": "var_keyword"})
    doc = ast.get_docstring(node)
    info = {
        "name": node.name,
        "params": params,
        "returns": map_annotation(node.returns),
        "returns_annotation": _unparse(node.returns) if node.returns is not None else None,
        "doc": doc.strip().splitlines()[0][:200] if doc and doc.strip() else None,
    }
    if isinstance(node, ast.AsyncFunctionDef):
        info["async"] = True
    elif _has_yield(node):
        info["generator"] = True
    return info


def describe_source(path):
    """Describe public module-level functions of a .py file without running it."""
    with open(path, "rb") as f:
        src = f.read()
    try:
        tree = ast.parse(src, filename=path)
    except SyntaxError as e:
        raise ValueError("%s line %s: %s" % (os.path.basename(path), e.lineno, e.msg))
    exported = None
    for node in tree.body:  # honour a literal __all__
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == "__all__" for t in node.targets):
            try:
                exported = set(ast.literal_eval(node.value))
            except Exception:
                exported = None
    out = []
    for node in tree.body:
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            if exported is not None:
                if node.name not in exported:
                    continue
            elif node.name.startswith("_"):
                continue
            out.append(_describe_def(node))
    return out


def _annotation_text(a):
    if a is inspect.Parameter.empty or a is inspect.Signature.empty:
        return None
    if isinstance(a, str):
        return a
    if isinstance(a, type):
        return a.__qualname__ if a.__module__ == "builtins" else "%s.%s" % (a.__module__, a.__qualname__)
    return repr(a).replace("typing.", "")


def _map_text(text):
    if text is None:
        return "any"
    try:
        return map_annotation(ast.parse(text, mode="eval").body)
    except SyntaxError:
        return "any"


def _describe_callable(name, fn):
    try:
        sig = inspect.signature(fn)
    except (ValueError, TypeError):
        return {"name": name, "params": [
            {"name": "*args", "type": "any", "annotation": None, "default": None, "kind": "var_positional"},
            {"name": "**kwargs", "type": "any", "annotation": None, "default": None, "kind": "var_keyword"}],
            "returns": "any", "returns_annotation": None, "doc": _doc_line(fn), "signature": False}
    params = []
    for p in sig.parameters.values():
        t = _annotation_text(p.annotation)
        prefix = "*" if p.kind == p.VAR_POSITIONAL else "**" if p.kind == p.VAR_KEYWORD else ""
        params.append({
            "name": prefix + p.name,
            "type": _map_text(t),
            "annotation": t,
            "default": None if p.default is inspect.Parameter.empty else repr(p.default),
            "kind": {p.POSITIONAL_ONLY: "positional", p.POSITIONAL_OR_KEYWORD: "positional",
                     p.VAR_POSITIONAL: "var_positional", p.KEYWORD_ONLY: "keyword_only",
                     p.VAR_KEYWORD: "var_keyword"}[p.kind],
        })
    rt = _annotation_text(sig.return_annotation)
    info = {"name": name, "params": params, "returns": _map_text(rt), "returns_annotation": rt, "doc": _doc_line(fn)}
    if inspect.isgeneratorfunction(fn):
        info["generator"] = True
    return info


def _doc_line(fn):
    d = inspect.getdoc(fn)
    return d.strip().splitlines()[0][:200] if d and d.strip() else None


def describe_module_object(mod):
    """Describe a live module (installed modules, or files that have no source)."""
    root = (getattr(mod, "__name__", "") or "").split(".")[0]
    names = getattr(mod, "__all__", None)
    out = []
    for name in sorted(names if names is not None else dir(mod)):
        if names is None and name.startswith("_"):
            continue
        try:
            obj = getattr(mod, name)
        except Exception:
            continue
        if not (inspect.isfunction(obj) or inspect.isbuiltin(obj) or type(obj).__name__ == "ufunc"):
            continue
        omod = (getattr(obj, "__module__", None) or "").split(".")[0]
        if names is None and omod and omod != root and omod != "builtins":
            continue  # re-exported from an unrelated package
        out.append(_describe_callable(name, obj))
    return out


def describe_target(target):
    """`target` is a path to a .py file or an importable module name."""
    if target.endswith(".py") or os.path.isfile(target):
        return describe_source(target)
    spec = None
    try:
        spec = importlib.util.find_spec(target)
    except (ImportError, ValueError):
        pass
    if spec is None:
        raise ValueError("no python file or module named %r" % target)
    origin = getattr(spec, "origin", None)
    mod = importlib.import_module(target)
    funcs = describe_module_object(mod)
    if not funcs and origin and origin.endswith(".py") and os.path.isfile(origin):
        funcs = describe_source(origin)
    return funcs


# ---------------------------------------------------------------------------------------------------------------------
# user-code output capture
# ---------------------------------------------------------------------------------------------------------------------
class _Capture:
    """Replaces sys.stdout / sys.stderr. Text is buffered and sent as log frames on the active connection."""

    def __init__(self, worker):
        self.w = worker
        self.pending = []  # [stream, text]
        self.size = 0
        self.last = time.monotonic()
        self.lock = threading.Lock()

    def stream(self, name):
        return _Stream(self, name)

    def add(self, name, text):
        if not text:
            return 0
        with self.lock:
            if self.pending and self.pending[-1][0] == name:
                self.pending[-1][1] += text
            else:
                self.pending.append([name, text])
            self.size += len(text)
            due = self.size > 65536 or (time.monotonic() - self.last > 0.05 and "\n" in text)
        if due:
            self.flush()
        return len(text)

    def flush(self):
        with self.lock:
            pending, self.pending, self.size = self.pending, [], 0
            self.last = time.monotonic()
        conn = self.w.conn
        for name, text in pending:
            if conn is not None and self.w.send_ok:
                try:
                    send_frame(conn, sv.encode_parts({"log": text, "stream": name}))
                    continue
                except OSError:
                    self.w.send_ok = False
            try:
                _real_stderr.write(text)
                _real_stderr.flush()
            except Exception:
                pass


class _Stream:
    encoding = "utf-8"
    errors = "replace"

    def __init__(self, cap, name):
        self.cap, self.name = cap, name

    def write(self, s):
        if not isinstance(s, str):
            s = str(s)
        return self.cap.add(self.name, s)

    def writelines(self, lines):
        for ln in lines:
            self.write(ln)

    def flush(self):
        self.cap.flush()

    def isatty(self):
        return False

    def fileno(self):
        raise OSError("scrub worker streams have no file descriptor")

    def readable(self):
        return False

    def writable(self):
        return True

    def seekable(self):
        return False

    closed = False


# ---------------------------------------------------------------------------------------------------------------------
# framing
# ---------------------------------------------------------------------------------------------------------------------
def recv_exact(sock, n):
    """Read exactly n bytes (bytearray); raises ConnectionError on EOF."""
    buf = bytearray(n)
    view = memoryview(buf)
    got = 0
    while got < n:
        r = sock.recv_into(view[got:], min(n - got, 1 << 20))
        if r == 0:
            raise ConnectionError("connection closed")
        got += r
    return buf


def read_frame(sock):
    """Next frame payload, or None on a clean EOF between frames."""
    head = bytearray(4)
    got = 0
    while got < 4:
        r = sock.recv_into(memoryview(head)[got:], 4 - got)
        if r == 0:
            if got == 0:
                return None
            raise ConnectionError("connection closed inside a frame header")
        got += r
    n = int.from_bytes(head, "little")
    if n > MAX_FRAME:
        raise ConnectionError("frame of %d bytes is too large" % n)
    return recv_exact(sock, n)


def send_frame(sock, parts):
    """Send `u32 length` + payload parts. Small payloads go out in one send; big blocks are passed through."""
    total = sum(len(p) for p in parts)
    head = total.to_bytes(4, "little")
    if total <= (1 << 20):
        sock.sendall(head + b"".join(parts))
        return
    sock.sendall(head)
    batch = bytearray()
    for p in parts:
        if len(p) >= 65536:
            if batch:
                sock.sendall(batch)
                batch = bytearray()
            sock.sendall(p)
        else:
            batch += p
            if len(batch) >= 65536:
                sock.sendall(batch)
                batch = bytearray()
    if batch:
        sock.sendall(batch)


# ---------------------------------------------------------------------------------------------------------------------
# the worker
# ---------------------------------------------------------------------------------------------------------------------
class UserError(Exception):
    """An error to report to the client without a python traceback."""


class _Entry:
    __slots__ = ("key", "module", "path", "mtime", "size", "deps", "modname")

    def __init__(self):
        self.key = self.module = self.path = self.modname = None
        self.mtime = self.size = 0
        self.deps = {}


def _stat_sig(path):
    st = os.stat(path)
    return (st.st_mtime_ns, st.st_size)


class Worker:
    def __init__(self, tables_as="dict", token=None, extra_paths=()):
        self.tables_as = tables_as
        self.token = token
        self.entries = {}  # absolute path -> _Entry (files) / "module:name" -> _Entry
        self.aliases = {}
        self.conn = None
        self.send_ok = True
        self.stop = False
        self.capture = _Capture(self)
        self.user_dirs = set()
        for p in extra_paths:
            ap = os.path.abspath(p)
            if ap not in sys.path:
                sys.path.insert(0, ap)

    # -- imports ------------------------------------------------------------------------------------------------------
    def _user_files(self, root):
        """Modules (other than the main one) loaded from under `root`, with their file signatures."""
        deps = {}
        root = os.path.normcase(root)
        for name, m in list(sys.modules.items()):
            f = getattr(m, "__file__", None)
            if not f or name in ("scrub_value", "scrub_worker", "__main__"):
                continue
            nf = os.path.normcase(os.path.abspath(f))
            if nf.startswith(root + os.sep) and "site-packages" not in nf:
                try:
                    deps[name] = (nf, _stat_sig(nf))
                except OSError:
                    pass
        return deps

    def _changed(self, ent):
        try:
            if _stat_sig(ent.path) != (ent.mtime, ent.size):
                return True
            for name, (f, sig) in ent.deps.items():
                if _stat_sig(f) != sig:
                    return True
        except OSError:
            return True
        return False

    def _purge(self, root):
        root = os.path.normcase(root)
        for name, m in list(sys.modules.items()):
            f = getattr(m, "__file__", None)
            if not f or name in ("scrub_value", "scrub_worker", "__main__"):
                continue
            nf = os.path.normcase(os.path.abspath(f))
            if nf.startswith(root + os.sep) and "site-packages" not in nf:
                del sys.modules[name]
        importlib.invalidate_caches()

    def import_file(self, path):
        ap = os.path.abspath(path)
        if not os.path.isfile(ap):
            raise UserError("python file not found: %s" % path)
        ent = self.entries.get(ap)
        if ent is not None and not self._changed(ent):
            return ent, False
        d = os.path.dirname(ap)
        if ent is not None:  # changed on disk: drop the module and every sibling it pulled in
            self._purge(d)
            sys.modules.pop(ent.modname, None)
        if d not in sys.path:
            sys.path.insert(0, d)
        self.user_dirs.add(d)
        stem = os.path.splitext(os.path.basename(ap))[0]
        modname = "scrub_user_%s_%x" % (stem.replace("-", "_").replace(" ", "_"), abs(hash(ap)) & 0xFFFFFF)
        spec = importlib.util.spec_from_file_location(modname, ap)
        if spec is None or spec.loader is None:
            raise UserError("cannot load %s as a python module" % path)
        mod = importlib.util.module_from_spec(spec)
        sys.modules[modname] = mod
        try:
            # compile the source directly: a stale __pycache__ entry can never shadow an edit made within the same second
            with open(ap, "rb") as fh:
                code = compile(fh.read(), ap, "exec", dont_inherit=True)
            exec(code, mod.__dict__)
        except BaseException:
            sys.modules.pop(modname, None)
            raise
        new = _Entry()
        new.key, new.module, new.path, new.modname = ap, mod, ap, modname
        new.mtime, new.size = _stat_sig(ap)
        new.deps = {n: v for n, v in self._user_files(d).items() if n != modname}
        self.entries[ap] = new
        return new, ent is not None

    def import_module(self, name):
        key = "module:" + name
        ent = self.entries.get(key)
        if ent is not None:
            return ent, False
        try:
            mod = importlib.import_module(name)
        except ImportError as e:
            raise UserError("cannot import python module %r: %s" % (name, e))
        ent = _Entry()
        ent.key, ent.module, ent.modname = key, mod, name
        self.entries[key] = ent
        return ent, False

    # -- ops ----------------------------------------------------------------------------------------------------------
    def op_import(self, req):
        alias = _need_text(req, "alias")
        if req.get("path") is not None:
            ent, reloaded = self.import_file(_need_text(req, "path"))
        elif req.get("module") is not None:
            ent, reloaded = self.import_module(_need_text(req, "module"))
        else:
            raise UserError("import needs a 'path' or a 'module'")
        self.aliases[alias] = ent
        funcs = [n for n in dir(ent.module) if not n.startswith("_") and callable(getattr(ent.module, n, None))]
        return {"reloaded": reloaded, "functions": funcs}

    def _resolve(self, ent, alias, fn):
        obj = ent.module
        for part in fn.split("."):
            if not part or part.startswith("_"):
                raise UserError("cannot call %s.%s: names starting with an underscore are private" % (alias, fn))
            try:
                obj = getattr(obj, part)
            except AttributeError:
                avail = sorted(n for n in dir(ent.module) if not n.startswith("_") and callable(getattr(ent.module, n, None)))
                hint = ""
                if avail:
                    import difflib
                    close = difflib.get_close_matches(part, avail, n=1)
                    hint = " (did you mean %r?)" % close[0] if close else " (available: %s)" % ", ".join(avail[:12])
                raise UserError("python alias %r has no function %r%s" % (alias, fn, hint))
        if not callable(obj):
            raise UserError("%s.%s is a %s, not a function" % (alias, fn, type(obj).__name__))
        return obj

    def op_call(self, req):
        alias = _need_text(req, "alias")
        fn = _need_text(req, "fn")
        ent = self.aliases.get(alias)
        if ent is None:
            raise UserError("unknown python alias %r: the program has not run `use python ... as %s`" % (alias, alias))
        obj = self._resolve(ent, alias, fn)
        args = req.get("args") or []
        kwargs = req.get("kwargs") or {}
        if not isinstance(args, (list, tuple)):
            raise UserError("call needs a list of arguments")
        if not isinstance(kwargs, dict):
            raise UserError("call needs a record of keyword arguments")
        if inspect.isgeneratorfunction(obj) or inspect.isasyncgenfunction(obj):
            raise UserError("%s.%s is a generator function; Scrub needs a value, so return a list instead "
                            "(for example list(...))" % (alias, fn))
        if inspect.iscoroutinefunction(obj):
            raise UserError("%s.%s is an async function; make it a plain function" % (alias, fn))
        result = obj(*args, **kwargs)
        if inspect.iscoroutine(result):
            result.close()
            raise UserError("%s.%s returned a coroutine; make it a plain function" % (alias, fn))
        return result, "%s.%s" % (alias, fn)

    def op_describe(self, req):
        if req.get("alias") is not None:
            alias = _need_text(req, "alias")
            ent = self.aliases.get(alias)
            if ent is None:
                raise UserError("unknown python alias %r" % alias)
            if ent.path:
                return describe_source(ent.path)
            return describe_module_object(ent.module)
        if req.get("path") is not None:
            return describe_source(_need_text(req, "path"))
        if req.get("module") is not None:
            return describe_target(_need_text(req, "module"))
        raise UserError("describe needs an 'alias', 'path' or 'module'")

    def hello_info(self):
        info = {"protocol": PROTOCOL, "python": sys.version.split()[0], "pid": os.getpid(),
                "numpy": None, "pyarrow": None, "pandas": None, "tables_as": self.tables_as}
        if sv.np is not None:
            info["numpy"] = sv.np.__version__
        for name in ("pyarrow", "pandas"):
            try:
                if importlib.util.find_spec(name) is not None:
                    info[name] = "installed"
            except (ImportError, ValueError):
                pass
        return info

    # -- serving ------------------------------------------------------------------------------------------------------
    def user_traceback(self, exc):
        """Traceback limited to frames in user code (the worker's own frames are dropped)."""
        tb = exc.__traceback__
        frames = [f for f in traceback.extract_tb(tb)
                  if os.path.abspath(f.filename) != os.path.abspath(__file__) and "importlib" not in f.filename]
        lines = []
        if frames:
            lines.append("Traceback (most recent call last):\n")
            lines.extend(traceback.format_list(frames))
        lines.extend(traceback.format_exception_only(type(exc), exc))
        return "".join(lines)

    def dispatch(self, req):
        """Run one request; returns (value, label). Raises on failure (never touches the socket)."""
        op = req.get("op") if isinstance(req, dict) else None
        if op == "ping":
            return "pong", "ping"
        if op == "import":
            return self.op_import(req), "import"
        if op == "call":
            return self.op_call(req)
        if op == "describe":
            return self.op_describe(req), "describe"
        if op == "hello":
            return self.hello_info(), "hello"
        if op == "shutdown":
            self.stop = True
            return "bye", "shutdown"
        raise UserError("unknown op %r" % (op,))

    def respond(self, frame):
        """Decode + run + answer one request frame. Socket errors propagate; everything else becomes ok:false."""
        try:
            req = sv.decode(frame, self.tables_as)
            value, what = self.dispatch(req)
            # {ok: true, value: <result>} framed by hand so error paths point into the result itself
            parts = [_OK_HEAD] + sv.encode_parts(value, what)
        except (UserError, sv.ScrubEncodeError) as e:
            parts = sv.encode_parts({"ok": False, "error": str(e), "traceback": ""})
        except sv.ScrubDecodeError as e:
            parts = sv.encode_parts({"ok": False, "error": "bad request: %s" % e, "traceback": ""})
        except BaseException as e:  # user code failed (including SystemExit and OSError subclasses)
            parts = sv.encode_parts({"ok": False, "error": "%s: %s" % (type(e).__name__, e),
                                     "traceback": self.user_traceback(e)})
        self.capture.flush()
        send_frame(self.conn, parts)

    def serve_connection(self, conn):
        self.conn = conn
        self.send_ok = True
        try:
            conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            conn.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 4 << 20)
            conn.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 << 20)
        except OSError:
            pass
        try:
            first = read_frame(conn)
            if first is None:
                return
            try:
                hello = sv.decode(first, self.tables_as)
            except sv.ScrubDecodeError:
                hello = None
            ok = isinstance(hello, dict) and hello.get("op") == "hello"
            if ok and self.token:
                ok = hmac.compare_digest(str(hello.get("token", "")), self.token)
            if not ok:
                send_frame(conn, sv.encode_parts({"ok": False, "traceback": "", "error":
                           "authentication failed: the first frame must be hello with the session token"}))
                return
            send_frame(conn, sv.encode_parts({"ok": True, "value": self.hello_info()}))
            while not self.stop:
                frame = read_frame(conn)
                if frame is None:
                    return
                self.respond(frame)
        finally:
            self.capture.flush()
            self.conn = None


def _need_text(req, key):
    v = req.get(key)
    if not isinstance(v, str) or not v:
        raise UserError("request is missing text field %r" % key)
    return v


def _stdin_watchdog():
    """Exit when the parent closes our stdin (parent died): no orphaned workers. Raw fd reads: a buffered reader
    held by a daemon thread makes interpreter shutdown abort."""
    try:
        fd = sys.stdin.fileno()
    except Exception:
        return
    try:
        while os.read(fd, 4096):
            pass
    except OSError:
        pass
    os._exit(0)


def serve(args):
    token = args.token or os.environ.get("SCRUB_PY_TOKEN") or None
    w = Worker(args.tables_as, token, args.path or [])
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.bind(("127.0.0.1", args.port))
    srv.listen(16)
    port = srv.getsockname()[1]
    # numpy is imported by scrub_value already; READY means the first call will not pay import costs
    out = sys.stdout
    out.write("READY %d\n" % port)
    out.flush()
    # from here on, C-level writes to fd 1 and python prints must not reach the protocol pipe
    try:
        os.dup2(2, 1)
    except OSError:
        pass
    sys.stdout = w.capture.stream("out")
    sys.stderr = w.capture.stream("err")
    if args.exit_on_stdin_eof:
        threading.Thread(target=_stdin_watchdog, daemon=True).start()
    while not w.stop:
        try:
            conn, _ = srv.accept()
        except OSError:
            break
        try:
            w.serve_connection(conn)
        except (ConnectionError, OSError) as e:
            _warn("connection ended: %s" % e)
        except Exception:
            _warn("internal error:\n" + traceback.format_exc())
        finally:
            try:
                conn.close()
            except OSError:
                pass
    srv.close()
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(prog="scrub_worker.py", description="Scrub python worker")
    ap.add_argument("--port", type=int, default=0, help="TCP port on 127.0.0.1 (0 = pick a free one)")
    ap.add_argument("--token", default=None, help="session token required in the first frame (or SCRUB_PY_TOKEN)")
    ap.add_argument("--path", action="append", default=[], help="extra directory for importing user modules")
    ap.add_argument("--tables-as", dest="tables_as", choices=("dict", "numpy", "pandas"), default="dict")
    ap.add_argument("--describe", metavar="TARGET", help="print the callables of a .py file or module as JSON and exit")
    ap.add_argument("--exit-on-stdin-eof", action="store_true", help="exit when stdin closes (parent process died)")
    args = ap.parse_args(argv)
    for p in args.path:
        d = os.path.abspath(p)
        if d not in sys.path:
            sys.path.insert(0, d)
    if args.describe is not None:
        try:
            funcs = describe_target(args.describe)
        except Exception as e:
            sys.stderr.write("error: %s\n" % e)
            return 2
        sys.stdout.write(json.dumps(funcs, ensure_ascii=True, indent=None) + "\n")
        return 0
    try:
        sys.stdout.reconfigure(encoding="utf-8")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    return serve(args)


if __name__ == "__main__":
    sys.exit(main())
