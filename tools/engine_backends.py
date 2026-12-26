#!/usr/bin/env python3
"""Freeze the engine backend contract (decision + C ABI headers/symbols).

Decision: the reusable engine owns policy and keeps backend-specific work
behind thin C/Objective-C bridges.  Blood host services (see
HOST_SERVICES.md) are backend-neutral; concrete window/input/timing, software
2D presentation, scene rendering, audio-device and scene-import backends are
declared by C headers under engine/ and implemented by the host target.

    python3 tools/engine_backends.py --check
    python3 tools/engine_backends.py --update
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = Path("engine/platform/backends.json")
DOC = Path("engine/platform/BACKENDS.md")

DECISION = "thin-c-objc-platform-bridges"
RATIONALE = (
    "Blood owns the reusable engine policy and data formats. Window creation, "
    "device input, GPU command submission, audio device output and image "
    "decode remain thin C/Objective-C bridges so unsupported hosts keep a "
    "working C fallback and each platform can supply its native implementation. "
    "The engine never links a specific windowing, GPU or audio SDK."
)


def render_markdown(data: dict) -> str:
    lines = [
        "# Engine backend contract",
        "",
        "`engine/platform/backends.json` is canonical;",
        "`python3 tools/engine_backends.py --check` verifies every listed header",
        "exists, declares its symbols and that an implementation under `engine/`",
        "defines them. Regenerate this file with `--update` after review.",
        "",
        "## Decision",
        "",
        f"**{data['decision']}** — {data['rationale']}",
        "",
        "Consequences:",
        "",
        "- Reusable subsystems (`engine/ai`, `engine/physics`, `engine/render`,",
        "  `engine/audio`, `engine/assets`, `engine/simulation`, ...) stay pure",
        "  Blood or standalone C11 and never include SDL, Metal, Vulkan or OS SDKs.",
        "- The standalone archive (`build/engine/libchupa_engine.a`,",
        "  `configure.py --engine-only`) contains `engine/` C sources except the",
        "  `engine/platform/` bridges; a game target supplies the bridges it needs.",
        "- Every backend operation has a C header contract under `engine/`. A",
        "  Blood host calls it through a documented `extern service` in its own",
        "  package (for example `NativeHost` in `games/halo/native/host.blood`);",
        "  a C host links the C bridge directly.",
        "- Backend-specific SDK types stay out of the headers: `sdl_host.h` and",
        "  `host_audio.h` expose opaque handles and plain data; `renderer3.h`",
        "  exposes scene buffers and poses; `glb.h` exposes imported scene data.",
        "",
        "## Contract headers",
        "",
        "| Contract | Header | Bridge sources | Symbols |",
        "| --- | --- | --- | ---: |",
    ]
    for contract in data["contracts"]:
        sources = ", ".join(f"`{path}`" for path in contract["sources"])
        lines.append(
            f"| {contract['name']} | `{contract['header']}` | {sources} | {len(contract['symbols'])} |"
        )
    lines.append("")
    for contract in data["contracts"]:
        lines.append(f"### {contract['name']}")
        lines.append("")
        lines.append(f"Header: `{contract['header']}`")
        lines.append("")
        for symbol in contract["symbols"]:
            lines.append(f"- `{symbol}`")
        lines.append("")
    lines.append("## SDK inputs (host-only)")
    lines.append("")
    lines.append("Only host targets add these dependencies; the engine archive never does:")
    lines.append("")
    for item in data["host_sdk_inputs"]:
        lines.append(f"- {item}")
    lines.append("")
    return "\n".join(lines)


def collect() -> tuple[dict, list[str]]:
    try:
        data = json.loads((ROOT / DATA).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}, [f"cannot read {DATA}"]
    problems: list[str] = []
    header_text = {}
    source_text = {}
    for contract in data["contracts"]:
        header = ROOT / contract["header"]
        if not header.is_file():
            problems.append(f"{contract['name']}: missing header {contract['header']}")
            header_text[contract["header"]] = ""
        else:
            header_text[contract["header"]] = header.read_text(encoding="utf-8")
        joined = []
        for source in contract["sources"]:
            path = ROOT / source
            if not path.is_file():
                problems.append(f"{contract['name']}: missing source {source}")
                continue
            joined.append(source_text.setdefault(source, path.read_text(encoding="utf-8")))
        combined = "\n".join(joined)
        for symbol in contract["symbols"]:
            declaration = re.search(rf"\b{re.escape(symbol)}\s*\(", header_text[contract["header"]])
            if not declaration:
                problems.append(f"{contract['name']}: {symbol} is not declared in {contract['header']}")
            implementation = re.search(rf"\b{re.escape(symbol)}\s*\(", combined)
            if not implementation:
                problems.append(f"{contract['name']}: {symbol} is not defined in {', '.join(contract['sources'])}")
    return data, problems


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true")
    group.add_argument("--update", action="store_true")
    args = parser.parse_args(argv)

    try:
        data, problems = collect()
    except (OSError, ValueError) as error:
        print(f"engine backends: {error}", file=sys.stderr)
        return 1
    if args.update:
        if problems:
            for problem in problems:
                print(f"ERROR {problem}", file=sys.stderr)
            return 1
        (ROOT / DOC).write_text(render_markdown(data), encoding="utf-8")
        print(f"engine backends: wrote {DOC}")
        return 0
    if problems:
        for problem in problems:
            print(f"ERROR {problem}", file=sys.stderr)
        return 1
    doc = ROOT / DOC
    if not doc.is_file() or doc.read_text(encoding="utf-8") != render_markdown(data):
        print("engine backends: BACKENDS.md is stale; run tools/engine_backends.py --update", file=sys.stderr)
        return 1
    total = sum(len(c["symbols"]) for c in data["contracts"])
    print(f"engine backends: {len(data['contracts'])} contracts, {total} symbols OK ({data['decision']})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
