#!/usr/bin/env python3
"""Validate math catalog TOML files (see docs/CATALOG.md).

usage: python tools/catalog_check.py [file.toml ...]      (default: every stdlib/math/*.toml)
Checks: schema, unique (name, parameter-type-list) across ALL catalog files (same name = overload, allowed only when
the parameter type lists differ), sig parses, header exists, cpp symbol appears in header, keywords >= 3, summary length.
Exit code 1 on any error.
"""
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INC = ROOT / "runtime" / "include" / "scrub"
RESERVED = set("""load use python module as over from to step when then otherwise end walk limit branch at in give jmp skip stop
repeat times while for each record define gives show say debug plot chart using with save where sort by desc asc summarize join on
left first last of select drop rename stack describe add and or not is between before after crosses above below ago true false none
outer idx int float bool text time clock list table any matrix tz""".split())
TYPES = {"float", "int", "bool", "text", "time", "clock", "series", "ints", "texts", "matrix", "any"}
KINDS = {"pure", "series", "stream"}
NAME = re.compile(r"^[a-z][a-z0-9_]*$")
CATEGORY = re.compile(r"^[a-z0-9_]+/[a-z0-9_]+$")


def parse_sig(sig: str):
    m = re.fullmatch(r"\s*\((.*)\)\s*->\s*(.+?)\s*", sig, re.S)
    if not m:
        raise ValueError("sig must look like '(a: float, n: int = 2) -> float'")
    params_s, ret = m.groups()
    params, seen_default = [], False
    depth, cur = 0, ""
    parts = []
    for ch in params_s:
        if ch == "," and depth == 0:
            parts.append(cur)
            cur = ""
            continue
        depth += ch in "([<"
        depth -= ch in ")]>"
        cur += ch
    if cur.strip():
        parts.append(cur)
    for p in parts:
        pm = re.fullmatch(r"\s*([a-z_][a-z0-9_]*)\s*:\s*([a-z]+)\s*(?:=\s*(.+?))?\s*", p)
        if not pm:
            raise ValueError(f"bad parameter '{p.strip()}'")
        n, t, d = pm.groups()
        if t not in TYPES:
            raise ValueError(f"unknown type '{t}' in parameter '{n}'")
        if d is not None:
            seen_default = True
        elif seen_default:
            raise ValueError(f"parameter '{n}' without default follows a default")
        params.append((n, t, d))
    ret = ret.strip()
    if ret.startswith("("):
        rets = [r.strip() for r in ret[1:-1].split(",")]
        for r in rets:
            t = r.split(":")[-1].strip()
            if t not in TYPES:
                raise ValueError(f"unknown return type '{t}'")
    elif ret not in TYPES:
        raise ValueError(f"unknown return type '{ret}'")
    return params, ret


def sigkey(e, kind_key):
    if kind_key == "const":
        return "const"
    try:
        params, _ = parse_sig(e.get("sig", ""))
    except ValueError:
        return "?"
    return "(" + ",".join(t for _, t, _ in params) + ")"


def main(argv):
    files = [Path(a) if Path(a).is_absolute() else ROOT / a for a in argv] or sorted((ROOT / "stdlib" / "math").glob("*.toml"))
    checking = {f.resolve() for f in files}
    errors = []
    seen = {}  # (name, sigkey) -> where
    for f in sorted((ROOT / "stdlib" / "math").glob("*.toml")):
        if f.resolve() in checking:
            continue
        try:
            d = tomllib.loads(f.read_text(encoding="utf-8"))
        except Exception:
            continue
        for kk in ("fn", "const"):
            for e in d.get(kk, []):
                for n in [e.get("name")] + list(e.get("aliases", [])):
                    if n:
                        seen.setdefault((n, sigkey(e, kk)), f.name)
    n_fn = n_const = 0
    for f in files:
        try:
            d = tomllib.loads(f.read_text(encoding="utf-8"))
        except Exception as ex:
            errors.append(f"{f.name}: TOML parse error: {ex}")
            continue
        for kind_key in ("fn", "const"):
            for i, e in enumerate(d.get(kind_key, [])):
                where = f"{f.name}[{kind_key} #{i} {e.get('name', '?')}]"

                def err(msg):
                    errors.append(f"{where}: {msg}")

                name = e.get("name", "")
                sk = sigkey(e, kind_key)
                for n in [name] + list(e.get("aliases", [])):
                    if not NAME.match(n):
                        err(f"bad name/alias '{n}'")
                    if n in RESERVED:
                        err(f"'{n}' is a reserved word")
                    prev = seen.get((n, sk))
                    if prev and prev != where:
                        err(f"duplicate '{n}' with parameter types {sk} (also {prev})")
                    seen[(n, sk)] = where
                if not CATEGORY.match(e.get("category", "")):
                    err("category must look like 'area/subarea'")
                summ = e.get("summary", "")
                if not summ or len(summ) > 100:
                    err("summary required, <= 100 chars")
                if len(e.get("keywords", [])) < 3:
                    err("keywords: need >= 3")
                cpp, header = e.get("cpp", ""), e.get("header", "")
                hp = INC / header
                if not header or not hp.exists():
                    err(f"header '{header}' not found under runtime/include/scrub/")
                else:
                    sym = cpp.split("::")[-1]
                    if not re.search(rf"\b{re.escape(sym)}\b", hp.read_text(encoding="utf-8", errors="replace")):
                        err(f"symbol '{sym}' not found in {header}")
                if kind_key == "fn":
                    n_fn += 1
                    if e.get("kind") not in KINDS:
                        err(f"kind must be one of {sorted(KINDS)}")
                    try:
                        params_, _ = parse_sig(e.get("sig", ""))
                        if e.get("kind") == "stream":
                            ins = e.get("inputs")
                            if not isinstance(ins, int) or ins < 1 or ins > len(params_):
                                err("stream entries need integer `inputs` (1..number of params)")
                    except ValueError as ex:
                        err(str(ex))
                else:
                    n_const += 1
                    if e.get("type") not in ("float", "int", "text", "bool"):
                        err("const type must be float|int|text|bool")
                    if "value" not in e:
                        err("const needs value")
    print(f"checked {len(files)} file(s): {n_fn} functions, {n_const} constants, {len(errors)} error(s)")
    for er in errors[:200]:
        print("  ERROR", er)
    if len(errors) > 200:
        print(f"  ... and {len(errors) - 200} more")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
