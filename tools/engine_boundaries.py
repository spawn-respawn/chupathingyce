#!/usr/bin/env python3
"""Freeze the host-service boundary of the reusable Blood engine.

The engine's Blood packages declare every external dependency as an
``extern service`` with an explicit C symbol.  This tool parses those
declarations and the ``ffi`` symbol lists from each ``package.blood`` and pins
the resulting contract in ``engine/platform/host_services.json`` and
``engine/platform/HOST_SERVICES.md``.  Any added, removed or changed host
service or package FFI symbol fails ``--check`` until the files are reviewed
and regenerated with ``--update``.

    python3 tools/engine_boundaries.py --check
    python3 tools/engine_boundaries.py --update
    python3 tools/engine_boundaries.py --list
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENGINE = Path("engine")
DATA = Path("engine/platform/host_services.json")
DOC = Path("engine/platform/HOST_SERVICES.md")

SERVICE_RE = re.compile(r"extern\s+service\s+(\w+)\s*\{(.*?)\}", re.S)
FN_RE = re.compile(
    r"fn\s+(\w+)\s*\((.*?)\)\s*(?:->\s*([^\s=]+))?\s*=\s*\"([^\"]+)\"",
    re.S,
)
FFI_RE = re.compile(r"ffi:\s*Ffi\s*\{\s*symbols:\s*\[(.*?)\]", re.S)
EXPORT_RE = re.compile(r"@export\(\"([^\"]+)\"\)")


def norm(text: str) -> str:
    return " ".join(text.split())


def parse_package(path: Path, root: Path) -> dict:
    text = path.read_text(encoding="utf-8")
    name = re.search(r"name:\s*\"([^\"]+)\"", text)
    entry = re.search(r"entry:\s*\"([^\"]+)\"", text)
    ffi = FFI_RE.search(text)
    symbols = re.findall(r"\"([^\"]+)\"", ffi.group(1)) if ffi else []
    return {
        "path": path.relative_to(root).as_posix(),
        "name": name.group(1) if name else None,
        "entry": entry.group(1) if entry else None,
        "ffi_symbols": symbols,
    }


def collect(root: Path = ROOT) -> tuple[dict, list[str]]:
    engine = root / ENGINE
    packages = {}
    for path in sorted(engine.rglob("package.blood")):
        info = parse_package(path, root)
        packages[info["path"]] = info

    services = {}
    declared_exports = set()
    problems: list[str] = []
    for path in sorted(engine.rglob("*.blood")):
        rel = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8")
        declared_exports.update(EXPORT_RE.findall(text))
        for match in SERVICE_RE.finditer(text):
            name = match.group(1)
            if name in services:
                problems.append(f"duplicate extern service {name} in {rel}")
                continue
            functions = []
            for fn in FN_RE.finditer(match.group(2)):
                functions.append({
                    "name": fn.group(1),
                    "symbol": fn.group(4),
                    "params": norm(fn.group(2)),
                    "returns": norm(fn.group(3) or "()"),
                })
            if not functions:
                problems.append(f"empty extern service {name} in {rel}")
            services[name] = {"service": name, "file": rel, "functions": functions}

    package_symbols = {}
    for path, info in packages.items():
        seen = set()
        for symbol in info["ffi_symbols"]:
            if symbol in seen:
                problems.append(f"{path}: duplicate ffi symbol {symbol}")
            seen.add(symbol)
            package_symbols[symbol] = path

    service_symbols = {}
    for service in services.values():
        for fn in service["functions"]:
            symbol = fn["symbol"]
            if symbol in service_symbols:
                problems.append(f"symbol {symbol} bound by both {service_symbols[symbol]} and {service['service']}")
            service_symbols[symbol] = service["service"]
            if symbol not in package_symbols:
                problems.append(f"{service['file']}: {symbol} is not in its package.blood ffi symbols")

    # Host/connector imports are every symbol bound by an extern service,
    # regardless of prefix, plus the legacy chupa_host_* convention.
    host_imports = sorted(s for s in package_symbols
                          if s.startswith("chupa_host_") or s in service_symbols)
    exports = sorted(s for s in package_symbols if s not in host_imports)
    for symbol in host_imports:
        if symbol not in service_symbols:
            problems.append(f"host import {symbol} has no extern service declaration")
    for symbol in exports:
        if symbol not in declared_exports:
            problems.append(f"ffi export {symbol} has no @export declaration")
    for symbol in sorted(declared_exports):
        if symbol not in package_symbols:
            problems.append(f"@export {symbol} is missing from a package.blood ffi list")

    data = {
        "version": 1,
        "comment": "Frozen host boundary for the standalone Blood engine. Regenerate with tools/engine_boundaries.py --update.",
        "services": [services[name] for name in sorted(services)],
        "host_imports": host_imports,
        "exports": exports,
        "packages": [packages[path] for path in sorted(packages)],
    }
    return data, problems


def render_markdown(data: dict) -> str:
    lines = [
        "# Engine host services",
        "",
        "This is the frozen boundary between the reusable Blood engine and the",
        "host/platform. `engine/platform/host_services.json` is canonical;",
        "`python3 tools/engine_boundaries.py --check` fails on any added, removed or",
        "changed service, signature, package symbol list, or C symbol.",
        "",
        "Rules for host implementations:",
        "",
        "- Services are synchronous. A call returns before the engine resumes.",
        "- Callback/context pairs are opaque integers supplied by the caller; the",
        "  host invokes them only during the call that received them.",
        "- Slices (`[T]`) are borrowed for the duration of the call only. The host",
        "  must not retain pointers.",
        "- Out-parameters (`mut out: [T]`) are caller-owned and may be written only",
        "  on success.",
        "- The engine never stores host handles in global state; the host owns every",
        "  allocation and lifecycle behind the opaque handles.",
        "- `ffi` symbol lists must match this file. `chupa_host_*` symbols are",
        "  imports; `chupa_blood_*` and `chupa_engine_*` symbols are C ABI exports.",
        "",
        f"Totals: {len(data['services'])} services, {len(data['host_imports'])} host imports, "
        f"{len(data['exports'])} exports, {len(data['packages'])} packages.",
        "",
        "## Platform bridge decision",
        "",
        "The backend decision is recorded in [BACKENDS.md](BACKENDS.md): the engine",
        "keeps these synchronous host services backend-neutral, and the concrete",
        "window/input/renderer/audio bridges stay behind the documented C ABI",
        "headers rather than being reimplemented in Blood.",
        "",
        "## Services",
        "",
    ]
    for service in data["services"]:
        lines.append(f"### `{service['service']}`")
        lines.append("")
        lines.append(f"`{service['file']}`")
        lines.append("")
        lines.append("| Function | C symbol | Parameters | Returns |")
        lines.append("| --- | --- | --- | --- |")
        for fn in service["functions"]:
            params = fn["params"].replace("|", "\\|")
            lines.append(f"| `{fn['name']}` | `{fn['symbol']}` | `{params}` | `{fn['returns']}` |")
        lines.append("")
    lines.append("## Host imports")
    lines.append("")
    lines.append("Every `chupa_host_*` symbol declared by an engine package:")
    lines.append("")
    for symbol in data["host_imports"]:
        lines.append(f"- `{symbol}`")
    lines.append("")
    lines.append("## C ABI exports")
    lines.append("")
    lines.append("Every non-host symbol exported by an engine package:")
    lines.append("")
    for symbol in data["exports"]:
        lines.append(f"- `{symbol}`")
    lines.append("")
    lines.append("## Packages")
    lines.append("")
    lines.append("| Package file | Name | Entry | Symbols |")
    lines.append("| --- | --- | --- | ---: |")
    for package in data["packages"]:
        lines.append(f"| `{package['path']}` | `{package['name']}` | `{package['entry']}` | {len(package['ffi_symbols'])} |")
    lines.append("")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true")
    group.add_argument("--update", action="store_true")
    group.add_argument("--list", action="store_true")
    args = parser.parse_args(argv)

    data, problems = collect(ROOT)
    if args.update:
        if problems:
            for problem in problems:
                print(f"ERROR {problem}", file=sys.stderr)
            return 1
        (ROOT / DATA).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
        (ROOT / DOC).write_text(render_markdown(data), encoding="utf-8")
        print(f"engine boundaries: wrote {DATA} and {DOC}")
        return 0
    if args.list:
        for service in data["services"]:
            for fn in service["functions"]:
                print(f"{service['service']}.{fn['name']} -> {fn['symbol']} ({service['file']})")
        return 0

    if problems:
        for problem in problems:
            print(f"ERROR {problem}", file=sys.stderr)
        return 1
    if not (ROOT / DATA).is_file() or not (ROOT / DOC).is_file():
        print("engine boundaries: missing frozen files; run tools/engine_boundaries.py --update", file=sys.stderr)
        return 1
    try:
        frozen = json.loads((ROOT / DATA).read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        print(f"engine boundaries: cannot read {DATA}: {error}", file=sys.stderr)
        return 1
    if frozen != data:
        print("engine boundaries: source differs from engine/platform/host_services.json", file=sys.stderr)
        print("review the change, then run: python3 tools/engine_boundaries.py --update", file=sys.stderr)
        return 1
    markdown = (ROOT / DOC).read_text(encoding="utf-8")
    if markdown != render_markdown(data):
        print("engine boundaries: engine/platform/HOST_SERVICES.md is stale", file=sys.stderr)
        print("run: python3 tools/engine_boundaries.py --update", file=sys.stderr)
        return 1
    print(f"engine boundaries: {len(data['services'])} services, {len(data['host_imports'])} host imports, "
          f"{len(data['exports'])} exports, {len(data['packages'])} packages OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
