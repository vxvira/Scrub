#!/usr/bin/env python3
"""Regenerate the search fixtures.

  catalog_supp.json  hand-written supplementary entries (supplementary.compact.txt) + extras.json
  catalog_real.json  whatever stdlib/math/*.toml contains right now (tools/catalog_to_json.py)
  catalog_all.json   real entries plus supplementary entries whose names are not in the real catalog

usage: py -3.15 app/test/fixtures/build_fixtures.py
"""
import importlib.util
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
spec = importlib.util.spec_from_file_location("catalog_to_json", ROOT / "tools" / "catalog_to_json.py")
c2j = importlib.util.module_from_spec(spec)
spec.loader.exec_module(c2j)


def parse_compact(path):
    fns = []
    for n, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split(" | ")]
        if len(parts) < 5:
            raise SystemExit(f"{path.name}:{n}: expected at least 5 fields, got {len(parts)}: {line[:80]}")
        parts += [""] * (10 - len(parts))
        names, category, kind, sig, summary, formula, kws, example, see, desc = parts[:10]
        names = [x.strip() for x in names.split(",") if x.strip()]
        e = {"name": names[0], "aliases": names[1:], "category": category, "kind": kind, "sig": sig, "summary": summary}
        if formula:
            e["formula"] = formula
        if desc:
            e["description"] = desc
        e["keywords"] = [k.strip() for k in kws.split(";") if k.strip()]
        if example:
            if "=>" in example:
                ex, res = example.split("=>", 1)
                e["example"], e["result"] = ex.strip(), res.strip()
            else:
                e["example"] = example
        e["see_also"] = [s.strip() for s in see.split(",") if s.strip()]
        fns.append(c2j.convert_fn(e))
    return fns


def main():
    supp_fns = parse_compact(HERE / "supplementary.compact.txt")
    extras = json.loads((HERE / "extras.json").read_text(encoding="utf-8"))
    supp = {"version": 1, "functions": supp_fns, "constants": extras["constants"], "keywords": extras["keywords"], "pages": extras["pages"]}
    (HERE / "catalog_supp.json").write_text(json.dumps(supp, ensure_ascii=False, indent=1), encoding="utf-8")

    files = c2j.load_toml_files([ROOT / "stdlib" / "math"])
    real_fns, real_consts = [], []
    for f in files:
        try:
            import tomllib
            d = tomllib.loads(f.read_text(encoding="utf-8"))
        except Exception as ex:
            print(f"skip {f.name}: {ex}", file=sys.stderr)
            continue
        real_fns += [c2j.convert_fn(e) for e in d.get("fn", []) if "name" in e and "sig" in e]
        real_consts += [c2j.convert_const(e) for e in d.get("const", []) if "name" in e]
    real = {"version": 1, "functions": real_fns, "constants": real_consts, "keywords": [], "pages": []}
    (HERE / "catalog_real.json").write_text(json.dumps(real, ensure_ascii=False, indent=1), encoding="utf-8")

    real_names = {e["name"] for e in real_fns} | {a for e in real_fns for a in e.get("aliases", [])}
    real_cnames = {e["name"] for e in real_consts}
    all_fns = list(real_fns) + [e for e in supp_fns if e["name"] not in real_names and not (set(e["aliases"]) & real_names)]
    all_consts = list(real_consts) + [e for e in supp["constants"] if e["name"] not in real_cnames]
    allc = {"version": 1, "functions": all_fns, "constants": all_consts, "keywords": supp["keywords"], "pages": supp["pages"]}
    (HERE / "catalog_all.json").write_text(json.dumps(allc, ensure_ascii=False, indent=1), encoding="utf-8")
    print(f"supplementary: {len(supp_fns)} fn, {len(supp['constants'])} const, {len(supp['keywords'])} kw, {len(supp['pages'])} pages")
    print(f"real:          {len(real_fns)} fn, {len(real_consts)} const ({len(files)} toml files)")
    print(f"all:           {len(all_fns)} fn, {len(all_consts)} const")


if __name__ == "__main__":
    main()
