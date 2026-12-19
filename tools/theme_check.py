#!/usr/bin/env python3
"""Validates the built-in themes in stdlib/themes/*.theme (Python 3.12, tomllib).

Checks, per theme file:
  * `name` and `base` ("dark" | "light") exist; names are unique
  * every key of app/src/renderer/ui-vars.json is defined in [ui], [syntax] and [chart], and no unknown key is present
  * every color is #rrggbb or #rrggbbaa
  * chart.series has at least `seriesMin` colors
  * WCAG contrast of each syntax.* color against ui.background is at least 4.5 (comment: at least 3.0)
  * Scrub Dark / Scrub Light match the fallbacks in app/src/renderer/theme/defaults.ts (the app's built-in palettes)

Usage: python tools/theme_check.py [theme files or directories ...]   (default: stdlib/themes)
Exit status 0 when clean, 1 otherwise.
"""
from __future__ import annotations

import json
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VARS = ROOT / "app" / "src" / "renderer" / "ui-vars.json"
DEFAULTS = ROOT / "app" / "src" / "renderer" / "theme" / "defaults.ts"
DEFAULT_DIR = ROOT / "stdlib" / "themes"

HEX = re.compile(r"^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$")
MIN_CONTRAST = 4.5
MIN_COMMENT_CONTRAST = 3.0


def srgb_to_linear(v: float) -> float:
    v /= 255
    return v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4


def luminance(color: str) -> float:
    r, g, b = (int(color[i:i + 2], 16) for i in (1, 3, 5))
    return 0.2126 * srgb_to_linear(r) + 0.7152 * srgb_to_linear(g) + 0.0722 * srgb_to_linear(b)


def contrast(a: str, b: str) -> float:
    la, lb = luminance(a), luminance(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


def collect(args: list[str]) -> list[Path]:
    targets = [Path(a) for a in args] or [DEFAULT_DIR]
    files: list[Path] = []
    for t in targets:
        files += sorted(t.glob("*.theme")) if t.is_dir() else [t]
    return files


def check_colors(table: dict, expected: list[str], section: str, errors: list[str]) -> None:
    for key in expected:
        if key not in table:
            errors.append(f"[{section}] missing key '{key}'")
        elif not isinstance(table[key], str) or not HEX.match(table[key]):
            errors.append(f"[{section}] {key} = {table[key]!r} is not #rrggbb or #rrggbbaa")
    for key in table:
        if key not in expected:
            errors.append(f"[{section}] unknown key '{key}'")


def check_theme(path: Path, spec: dict, names: dict[str, Path]) -> tuple[list[str], dict | None]:
    errors: list[str] = []
    try:
        data = tomllib.loads(path.read_text(encoding="utf8"))
    except (tomllib.TOMLDecodeError, OSError) as e:
        return [f"cannot parse: {e}"], None

    name = data.get("name")
    if not isinstance(name, str) or not name:
        errors.append("missing top-level name")
    elif name in names:
        errors.append(f"duplicate theme name '{name}' (also in {names[name].name})")
    else:
        names[name] = path
    if data.get("base") not in ("dark", "light"):
        errors.append(f"base must be \"dark\" or \"light\", got {data.get('base')!r}")
    for sec in ("ui", "syntax", "chart"):
        if not isinstance(data.get(sec), dict):
            errors.append(f"missing table [{sec}]")
    if errors and any(e.startswith("missing table") for e in errors):
        return errors, data

    check_colors(data["ui"], [k["key"] for k in spec["ui"]], "ui", errors)
    check_colors(data["syntax"], [k["key"] for k in spec["syntax"]], "syntax", errors)

    chart = data["chart"]
    for key in ("up", "down"):
        if key not in chart:
            errors.append(f"[chart] missing key '{key}'")
        elif not isinstance(chart[key], str) or not HEX.match(chart[key]):
            errors.append(f"[chart] {key} = {chart[key]!r} is not a valid color")
    series = chart.get("series")
    if not isinstance(series, list) or len(series) < spec["seriesMin"]:
        errors.append(f"[chart] series needs at least {spec['seriesMin']} colors")
    else:
        for i, c in enumerate(series, 1):
            if not isinstance(c, str) or not HEX.match(c):
                errors.append(f"[chart] series[{i}] = {c!r} is not a valid color")
    for key in chart:
        if key not in ("up", "down", "series"):
            errors.append(f"[chart] unknown key '{key}'")

    bg = data["ui"].get("background")
    if isinstance(bg, str) and HEX.match(bg):
        for key, color in data["syntax"].items():
            if not (isinstance(color, str) and HEX.match(color)):
                continue
            need = MIN_COMMENT_CONTRAST if key == "comment" else MIN_CONTRAST
            ratio = contrast(color[:7], bg[:7])
            if ratio < need:
                errors.append(f"syntax.{key} {color} on background {bg}: contrast {ratio:.2f} < {need}")
    return errors, data


def parse_defaults() -> dict[str, dict]:
    """Reads DARK and LIGHT out of defaults.ts without a TypeScript toolchain."""
    text = DEFAULTS.read_text(encoding="utf8")
    out: dict[str, dict] = {}
    for const, theme_name in (("DARK", "Scrub Dark"), ("LIGHT", "Scrub Light")):
        m = re.search(rf"export const {const}: Palette = \{{(.*?)\n\}};", text, re.S)
        if not m:
            continue
        body = m.group(1)
        pal: dict[str, dict] = {}
        for sec in ("ui", "syntax"):
            sm = re.search(rf"\b{sec}: \{{(.*?)\}},", body, re.S)
            pal[sec] = dict(re.findall(r"(\w+): '(#[0-9a-fA-F]{6,8})'", sm.group(1))) if sm else {}
        cm = re.search(r"chart: \{(.*?)\n  \},", body, re.S)
        if cm:
            chunk = cm.group(1)
            pal["chart"] = {
                "up": (re.search(r"up: '(#[0-9a-fA-F]+)'", chunk) or [None, None])[1],
                "down": (re.search(r"down: '(#[0-9a-fA-F]+)'", chunk) or [None, None])[1],
                "series": re.findall(r"'(#[0-9a-fA-F]{6,8})'", (re.search(r"series: \[(.*?)\]", chunk, re.S) or [None, ""])[1]),
            }
        out[theme_name] = pal
    return out


def check_defaults_mirror(themes: dict[str, dict]) -> list[str]:
    errors: list[str] = []
    defaults = parse_defaults()
    for name, pal in defaults.items():
        theme = themes.get(name)
        if theme is None:
            errors.append(f"defaults.ts has {name} but stdlib has no such theme")
            continue
        for sec in ("ui", "syntax"):
            for key, val in pal[sec].items():
                if theme[sec].get(key, "").lower() != val.lower():
                    errors.append(f"{name}: {sec}.{key} is {theme[sec].get(key)} but defaults.ts says {val}")
        if pal.get("chart") and theme["chart"] != pal["chart"]:
            errors.append(f"{name}: [chart] differs from defaults.ts")
    return errors


def main(argv: list[str]) -> int:
    spec = json.loads(VARS.read_text(encoding="utf8"))
    files = collect(argv)
    if not files:
        print("theme_check: no .theme files found", file=sys.stderr)
        return 1
    names: dict[str, Path] = {}
    loaded: dict[str, dict] = {}
    bad = 0
    for f in files:
        errs, data = check_theme(f, spec, names)
        if data and isinstance(data.get("name"), str):
            loaded[data["name"]] = data
        if errs:
            bad += 1
            print(f"FAIL {f.name}")
            for e in errs:
                print(f"  {e}")
        else:
            print(f"ok   {f.name}")
    if not argv:
        mirror = check_defaults_mirror(loaded)
        if mirror:
            bad += 1
            print("FAIL defaults.ts mirror")
            for e in mirror:
                print(f"  {e}")
    print(f"{len(files)} themes checked, {bad} with problems")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
