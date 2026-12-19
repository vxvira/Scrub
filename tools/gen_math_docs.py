#!/usr/bin/env python3
"""Generate docs/user/math-reference.md from stdlib/math/*.toml.

One section per category, one table row per function (name, signature, summary), and constants in their own
section. Run again whenever the catalog changes:  python tools/gen_math_docs.py
"""
import sys
import tomllib
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "user" / "math-reference.md"


def esc(s: str) -> str:
    return str(s).replace("|", "\\|").replace("\n", " ").strip()


def main() -> int:
    fns, consts = [], []
    for f in sorted((ROOT / "stdlib" / "math").glob("*.toml")):
        d = tomllib.loads(f.read_text(encoding="utf-8"))
        fns += d.get("fn", [])
        consts += d.get("const", [])
    by_cat = defaultdict(list)
    for fn in fns:
        by_cat[fn.get("category", "other")].append(fn)

    out = ["# Math reference", "",
           f"{len(fns)} functions and {len(consts)} constants. This page is generated from the function catalog; "
           "the app's **Docs** view searches the same data by name, by what you want to do, or by formula.", "",
           "How to read the tables: `pure` functions take numbers and give a number (`sqrt(x)`). `series` functions take a "
           "whole column or list (`mean(xs)`). `stream` functions are per-row indicators used inside `over` "
           "(`sma(close, 20)`), and are `nan` until they have enough rows. See [The math library](math.md).", ""]
    areas = defaultdict(list)
    for cat in sorted(by_cat):
        areas[cat.split("/")[0]].append(cat)
    out.append("## Contents")
    out.append("")
    for area in sorted(areas):
        n = sum(len(by_cat[c]) for c in areas[area])
        out.append(f"- [{area}](#{area.replace('_', '-')}) ({n})")
    if consts:
        out.append(f"- [constants](#constants) ({len(consts)})")
    out.append("")
    for area in sorted(areas):
        out.append(f"## {area}")
        out.append("")
        for cat in areas[area]:
            out.append(f"### {cat}")
            out.append("")
            out.append("| Function | Signature | What it does | Kind |")
            out.append("|---|---|---|---|")
            for fn in sorted(by_cat[cat], key=lambda x: x["name"]):
                name = fn["name"]
                al = fn.get("aliases") or []
                shown = f"`{name}`" + (f" <br>*also {', '.join(al)}*" if al else "")
                out.append(f"| {shown} | `{esc(fn.get('sig', ''))}` | {esc(fn.get('summary', ''))} | {fn.get('kind', 'pure')} |")
            out.append("")
    if consts:
        out.append("## constants")
        out.append("")
        out.append("| Name | Value | What it is |")
        out.append("|---|---|---|")
        for c in sorted(consts, key=lambda x: x["name"]):
            out.append(f"| `{c['name']}` | {esc(c.get('value', ''))} {esc(c.get('unit', ''))} | {esc(c.get('summary', ''))} |")
        out.append("")
    OUT.write_text("\n".join(out), encoding="utf-8", newline="\n")
    print(f"wrote {OUT.relative_to(ROOT)}: {len(fns)} functions, {len(consts)} constants, {OUT.stat().st_size // 1024} KB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
