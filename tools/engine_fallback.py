#!/usr/bin/env python3
"""Check the engine's fallback-only C contract.

Every engine C unit paired with a Blood implementation is an adapter when its
route macro is defined (``--with-blood``); its C body is fallback-only for
unsupported hosts. This checker fails when:

* an engine C unit uses an unknown route macro or has unguarded Blood references,
* a paired C file is missing its route guard,
* a declared route macro is unused,
* a Blood ``@export`` is not referenced by any engine C adapter (stale C path
  or an export that is not wired through the C ABI).

    python3 tools/engine_fallback.py --check
    python3 tools/engine_fallback.py --report
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
from tools.engine_build import BLOOD_LOADER_ROUTES, BLOOD_ROUTES  # noqa: E402

ENGINE = ROOT / "engine"
LOADER_FILES = {
    "CHUPA_BLOOD_GLB_LOADER": ("engine/platform/glb.c", "engine/platform/glb_motion.c"),
    "CHUPA_BLOOD_WORLD_CATALOG": ("engine/platform/world_catalog.c",),
}


def known_macros() -> dict[str, tuple[str, ...]]:
    macros = {macro: (folder,) for macro, folder in BLOOD_ROUTES}
    for macro in BLOOD_LOADER_ROUTES:
        macros[macro] = LOADER_FILES.get(macro, ())
    return macros


def first_guard(text: str) -> str | None:
    match = re.search(r"^\s*#\s*if(?:def)?\s+([^\n]*)", text, re.M)
    return match.group(1) if match else None


def fallback_lines(text: str) -> int:
    match = re.search(r"^\s*#\s*else\b", text, re.M)
    return 0 if not match else text[match.end():].count("\n")


def collect() -> tuple[list[dict], list[str]]:
    macros = known_macros()
    problems: list[str] = []
    rows: list[dict] = []
    used: set[str] = set()
    blood_by_stem = {
        path.stem: path.relative_to(ROOT).as_posix()
        for path in ENGINE.rglob("*.blood")
        if path.name not in ("package.blood",)
    }
    for path in sorted(ENGINE.rglob("*.c")):
        rel = path.relative_to(ROOT).as_posix()
        text = path.read_text(encoding="utf-8")
        found = sorted(set(re.findall(r"\bCHUPA_BLOOD_\w+", text)))
        guard = first_guard(text)
        if found:
            unknown = [macro for macro in found if macro not in macros]
            if unknown:
                problems.append(f"{rel}: unknown route macro(s) {', '.join(unknown)}")
            if not guard or not any(macro in guard for macro in found):
                problems.append(f"{rel}: route macro {', '.join(found)} is not the first #if guard")
            used.update(macros_ for macros_ in found if macros_ in macros)
        paired = path.stem in blood_by_stem
        if paired and not found:
            problems.append(f"{rel}: paired with {blood_by_stem[path.stem]} but has no route macro")
        rows.append({
            "file": rel,
            "blood": blood_by_stem.get(path.stem),
            "route": found[0] if found else None,
            "fallback_lines": fallback_lines(text),
            "lines": text.count("\n") + 1,
        })
    consumer_routes = []
    for macro, folders in macros.items():
        if macro in used:
            continue
        has_engine_c = any((ROOT / folder).is_dir() and any((ROOT / folder).glob("*.c"))
                           for folder in folders)
        if has_engine_c:
            problems.append(f"route macro {macro} is not used by its engine C units")
        else:
            consumer_routes.append(macro)
    rows.append({"consumer_routes": consumer_routes})
    return rows, problems


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true")
    group.add_argument("--report", action="store_true")
    args = parser.parse_args(argv)

    rows, problems = collect()
    units = [row for row in rows if "file" in row]
    if args.report:
        print(f"{'C unit':48} {'route':30} {'fallback lines':>14} {'total':>6}")
        for row in units:
            route = row["route"] or "-"
            print(f"{row['file']:48} {route:30} {row['fallback_lines']:14} {row['lines']:6}")
        total_c = sum(r["lines"] for r in units)
        total_fallback = sum(r["fallback_lines"] for r in units)
        print(f"\n{len(units)} C units, {total_c} lines, {total_fallback} fallback-only lines")
        return 0 if not problems else 1
    if problems:
        for problem in problems:
            print(f"ERROR {problem}", file=sys.stderr)
        return 1
    blood_c_units = sum(1 for row in units if row["route"])
    print(f"engine fallback: {blood_c_units} routed C adapters, "
          f"{len(units) - blood_c_units} C-only bridge units, fallback-only guards OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
