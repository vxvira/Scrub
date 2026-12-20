#!/usr/bin/env python3
"""Check the code samples in docs/user/*.md with `scrub check` (parse + type check only; no C++ compile).

Every fenced block tagged ```scrub is written to a scratch folder together with sample data and checked.
A block tagged ```scrub nocheck is skipped (fragments that are not whole programs, or need files that do not exist).
Each block is checked on its own. A block without a `load` line gets `prices.csv` loaded as `px` and
`helpers.py` imported as `helpers` in front of it.

Usage: python tools/serial.py --mem-gb 1 -- python tools/docs_test.py [page-substring ...]
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs" / "user"
SCRUB = Path(os.environ.get("SCRUB_BIN", ROOT / "target" / "dev" / "debug" / "scrub.exe"))
SCRATCH = ROOT / "target" / "docs_test"

PRELUDE = '''load "prices.csv" as px;
use python "helpers.py" as helpers;
'''


def blocks(text: str):
    for m in re.finditer(r"^```scrub([^\n]*)\n(.*?)^```", text, re.S | re.M):
        if "nocheck" in m.group(1):
            continue
        body = m.group(2)
        if body.lstrip().startswith("# docs: skip"):
            continue
        yield body


def main() -> int:
    wanted = [a for a in sys.argv[1:] if not a.startswith("-")]
    if SCRATCH.exists():
        shutil.rmtree(SCRATCH)
    SCRATCH.mkdir(parents=True)
    shutil.copy(ROOT / "examples" / "data" / "prices.csv", SCRATCH / "prices.csv")
    shutil.copy(ROOT / "tests" / "lang" / "data" / "helpers.py", SCRATCH / "helpers.py")
    shutil.copy(ROOT / "tests" / "lang" / "data" / "mini.csv", SCRATCH / "mini.csv")
    bad = 0
    pages = sorted(DOCS.glob("*.md"))
    for page in pages:
        if wanted and not any(w in page.stem for w in wanted):
            continue
        text = page.read_text(encoding="utf-8")
        bl = list(blocks(text))
        if not bl:
            continue
        failures = []
        for i, b in enumerate(bl, 1):
            # each block is checked alone with the prelude, so samples stay independent
            code = b
            if not re.search(r"^\s*load\s", code, re.M):
                code = PRELUDE + code
            f = SCRATCH / f"{page.stem}_{i}.scrub"
            f.write_text(code, encoding="utf-8", newline="\n")
            p = subprocess.run([str(SCRUB), "check", f.name], capture_output=True, text=True, cwd=str(SCRATCH),
                               encoding="utf-8", errors="replace", timeout=120)
            if p.returncode != 0:
                failures.append((i, (p.stdout + p.stderr).strip(), b))
        print(f"{'ok  ' if not failures else 'FAIL'} {page.name:24s} {len(bl)} sample(s)")
        for i, msg, b in failures:
            print(f"    sample {i}:")
            for line in msg.splitlines()[:6]:
                print("      " + line)
        bad += bool(failures)
    print(f"\n{bad} page(s) with problems")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
