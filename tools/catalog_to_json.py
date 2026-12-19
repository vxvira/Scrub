#!/usr/bin/env python3
"""Convert the math catalog TOML files into catalog.json (shape: docs/PROTOCOL.md, section catalog.json).

usage: python tools/catalog_to_json.py [--in DIR_OR_FILE ...] [--out catalog.json] [--keywords FILE] [--pages DIR]
                                       [--extra FILE.json]

  --in        TOML files or directories of *.toml (default: stdlib/math). Both `[[fn]]` tables and an inline
              `fn = [ {...}, ... ]` array are accepted (tomllib produces the same list either way).
  --out       output path ('-' for stdout). Default: target/catalog.json
  --keywords  JSON or TOML file with language keywords: {"keywords": [{name, summary, syntax, example}]} / [[keyword]]
  --pages     directory of markdown pages (docs/user): id = file stem, title = first '# ' heading,
              headings = '##' and '###' headings
  --extra     JSON file whose "keywords" / "pages" / "functions" / "constants" lists are appended

Run with Python 3.11+ (tomllib).
"""
import argparse
import json
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

FN_FIELDS = ("name", "aliases", "category", "kind", "sig", "summary", "formula", "description", "keywords",
             "example", "example_text", "result", "see_also")
CONST_FIELDS = ("name", "aliases", "category", "type", "value", "unit", "summary", "keywords")


def split_params(s):
    parts, depth, cur = [], 0, ""
    for ch in s:
        if ch == "," and depth == 0:
            parts.append(cur)
            cur = ""
            continue
        depth += ch in "([<"
        depth -= ch in ")]>"
        cur += ch
    if cur.strip():
        parts.append(cur)
    return parts


def parse_sig(sig):
    m = re.fullmatch(r"\s*\((.*)\)\s*->\s*(.+?)\s*", sig, re.S)
    if not m:
        return [], ""
    params = []
    for p in split_params(m.group(1)):
        pm = re.fullmatch(r"\s*([A-Za-z_]\w*)\s*:\s*([A-Za-z_]\w*)\s*(?:=\s*(.+?))?\s*", p)
        if pm:
            params.append({"name": pm.group(1), "type": pm.group(2), "default": pm.group(3)})
    return params, m.group(2).strip()


def load_toml_files(inputs):
    files = []
    for i in inputs:
        p = Path(i)
        if not p.is_absolute():
            p = Path.cwd() / p
        if p.is_dir():
            files.extend(sorted(p.glob("*.toml")))
        elif p.exists():
            files.append(p)
    return files


def convert_fn(e):
    out = {k: e[k] for k in FN_FIELDS if k in e}
    out.setdefault("aliases", [])
    out.setdefault("keywords", [])
    out.setdefault("see_also", [])
    for k in ("formula", "description", "example", "result"):
        out.setdefault(k, "")
    params, returns = parse_sig(e.get("sig", ""))
    out["params"] = params
    out["returns"] = returns
    return out


def convert_const(e):
    out = {k: e[k] for k in CONST_FIELDS if k in e}
    out.setdefault("aliases", [])
    out.setdefault("keywords", [])
    out["value"] = str(out.get("value", ""))
    out.setdefault("unit", "")
    return out


def scan_pages(d):
    pages = []
    root = Path(d)
    for f in sorted(root.glob("**/*.md")):
        text = f.read_text(encoding="utf-8", errors="replace")
        title, heads, summary = None, [], ""
        in_code = False
        for line in text.splitlines():
            if line.lstrip().startswith("```"):
                in_code = not in_code
                continue
            if in_code:
                continue
            m = re.match(r"^(#{1,3})\s+(.*?)\s*#*\s*$", line)
            if m:
                if len(m.group(1)) == 1 and title is None:
                    title = m.group(2)
                elif len(m.group(1)) > 1:
                    heads.append(m.group(2))
            elif not summary and title and line.strip() and not line.startswith(("|", ">", "-", "*", "!")):
                summary = re.sub(r"[`*_]", "", line.strip())[:160]
        rel = f.relative_to(root).as_posix()
        pages.append({"id": f.stem, "title": title or f.stem, "path": rel, "headings": heads, "summary": summary})
    return pages


def load_keywords(path):
    p = Path(path)
    if p.suffix == ".json":
        d = json.loads(p.read_text(encoding="utf-8"))
        return d["keywords"] if isinstance(d, dict) else d
    d = tomllib.loads(p.read_text(encoding="utf-8"))
    return d.get("keyword", d.get("keywords", []))


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--in", dest="inputs", nargs="*", default=[str(ROOT / "stdlib" / "math")])
    ap.add_argument("--out", default=str(ROOT / "target" / "catalog.json"))
    ap.add_argument("--keywords")
    ap.add_argument("--pages")
    ap.add_argument("--extra")
    a = ap.parse_args(argv)

    functions, constants = [], []
    errors = 0
    files = load_toml_files(a.inputs)
    for f in files:
        try:
            d = tomllib.loads(f.read_text(encoding="utf-8"))
        except Exception as ex:  # keep going: one broken file must not hide the others
            print(f"warning: {f.name}: {ex}", file=sys.stderr)
            errors += 1
            continue
        for e in d.get("fn", []):
            if "name" in e and "sig" in e:
                functions.append(convert_fn(e))
        for e in d.get("const", []):
            if "name" in e:
                constants.append(convert_const(e))

    cat = {"version": 1, "functions": functions, "constants": constants, "keywords": [], "pages": []}
    if a.keywords:
        cat["keywords"] = load_keywords(a.keywords)
    if a.pages:
        cat["pages"] = scan_pages(a.pages)
    if a.extra:
        ex = json.loads(Path(a.extra).read_text(encoding="utf-8"))
        for k in ("functions", "constants", "keywords", "pages"):
            cat[k].extend(ex.get(k, []))

    text = json.dumps(cat, ensure_ascii=False, indent=1)
    if a.out == "-":
        sys.stdout.write(text)
    else:
        out = Path(a.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text, encoding="utf-8")
    print(f"{len(files)} file(s): {len(functions)} functions, {len(constants)} constants, "
          f"{len(cat['keywords'])} keywords, {len(cat['pages'])} pages -> {a.out}", file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
