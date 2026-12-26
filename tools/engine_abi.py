#!/usr/bin/env python3
"""Generate the root ``chupa.engine`` C ABI wrappers from engine packages.

Blood static libraries only export ``@export`` roots belonging to the root
package; dependency packages' exports are not re-exported.  To make the
``chupa.engine`` package the single source of the engine archive, this tool
generates thin root wrappers in ``engine/chupa/abi.blood`` that call each
subpackage's plain Blood helper and keep the frozen C symbol names.

    python3 tools/engine_abi.py --check
    python3 tools/engine_abi.py --update
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENGINE = ROOT / "engine"
OUTPUT = Path("engine/chupa/abi.blood")

BUILTINS = {
    "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64",
    "bool", "str", "unit",
}
EXPORT_RE = re.compile(r'@export\("([^"]+)"\)\s*\n\s*pub\s+fn\s+(\w+)\s*\(')
TYPE_RE = re.compile(r"(?:pub\s+)?(?:struct|enum|type)\s+(\w+)")
SERVICE_RE = re.compile(r"extern\s+service\s+(\w+)\s*\{")


def balanced(text: str, index: int, open_char: str, close_char: str) -> tuple[str, int]:
    depth = 0
    start = index
    while index < len(text):
        if text[index] == open_char:
            depth += 1
        elif text[index] == close_char:
            depth -= 1
            if depth == 0:
                return text[start + 1:index], index + 1
        index += 1
    raise ValueError("unbalanced delimiter")


def split_top(text: str, separator: str = ",") -> list[str]:
    parts: list[str] = []
    depth = 0
    start = 0
    for index, char in enumerate(text):
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
        elif char == separator and depth == 0:
            parts.append(text[start:index].strip())
            start = index + 1
    tail = text[start:].strip()
    if tail:
        parts.append(tail)
    return parts


def package_dirs(root: Path) -> list[Path]:
    return [path for path in sorted((root / "engine").iterdir())
            if path.is_dir() and (path / "package.blood").is_file() and path.name != "chupa"]


def collect_types(root: Path):
    package_types: dict[str, set[str]] = {}
    type_namespaces: dict[str, set[str]] = {}
    package_ns: dict[str, str] = {}
    service_ns: dict[str, str] = {}
    for folder in package_dirs(root):
        manifest = (folder / "package.blood").read_text(encoding="utf-8")
        entry_match = re.search(r'entry:\s*"([^"]+)"', manifest)
        if entry_match is None:
            raise ValueError(f"{folder}/package.blood has no entry")
        entry = entry_match.group(1)
        package_ns[folder.name] = entry
        package_types[entry] = set()
        for path in sorted(folder.glob("*.blood")):
            text = path.read_text(encoding="utf-8")
            for name in TYPE_RE.findall(text):
                package_types[entry].add(name)
                type_namespaces.setdefault(name, set()).add(entry)
            for name in SERVICE_RE.findall(text):
                service_ns[name] = entry
    return package_types, type_namespaces, package_ns, service_ns


def qualify_type(text: str, namespace: str, package_types: dict[str, set[str]],
                 type_namespaces: dict[str, set[str]]) -> str:
    def replace(match: re.Match) -> str:
        token = match.group(1)
        if token in BUILTINS:
            return token
        if token in package_types.get(namespace, set()):
            return f"{namespace}.{token}"
        candidates = type_namespaces.get(token, set())
        if len(candidates) != 1:
            raise ValueError(f"type {token!r} is ambiguous or unknown in {namespace}: {sorted(candidates)}")
        return f"{next(iter(candidates))}.{token}"
    return re.sub(r"(?<![\w.])([A-Za-z_]\w*)(?![\w.])", replace, text)


def qualify_service_list(text: str, namespace: str, service_ns: dict[str, str]) -> str:
    result = []
    for item in split_top(text):
        if not item:
            continue
        token = item.strip()
        if token.startswith(("std.", "chupa.")):
            result.append(token)
        elif token in service_ns:
            result.append(f"{service_ns[token]}.{token}")
        else:
            raise ValueError(f"unknown service {token!r} in {namespace}")
    return ", ".join(result)


def parse_export_body(text: str, params_begin: int):
    params, index = balanced(text, params_begin, "(", ")")
    head_parts = []
    cursor = index
    while cursor < len(text):
        while cursor < len(text) and text[cursor].isspace():
            cursor += 1
        if cursor < len(text) and text[cursor] == "{":
            body, end = balanced(text, cursor, "{", "}")
            return params, head_parts, body, end
        rest = text[cursor:]
        if rest.startswith("->"):
            cursor += 2
            while cursor < len(text) and text[cursor].isspace():
                cursor += 1
            match = re.match(r"[A-Za-z_][\w.]*", text[cursor:])
            if not match:
                raise ValueError("bad return type")
            head_parts.append(("returns", match.group(0)))
            cursor += len(match.group(0))
        elif rest.startswith("needs"):
            cursor += 5
            while cursor < len(text) and text[cursor].isspace():
                cursor += 1
            if cursor >= len(text) or text[cursor] != "{":
                raise ValueError("bad needs clause")
            inner, cursor = balanced(text, cursor, "{", "}")
            head_parts.append(("needs", inner.strip()))
        elif rest.startswith("requires"):
            cursor += 8
            start = cursor
            while cursor < len(text) and text[cursor] != "{":
                cursor += 1
            head_parts.append(("requires", " ".join(text[start:cursor].split())))
        else:
            raise ValueError(f"unknown function head near {rest[:40]!r}")
    raise ValueError("function body missing")


def generate(root: Path = ROOT) -> str:
    package_types, type_namespaces, package_ns, service_ns = collect_types(root)
    chupa_manifest = (root / "engine/chupa/package.blood").read_text(encoding="utf-8")
    ffi_block = re.search(r"ffi:\s*Ffi\s*\{\s*symbols:\s*\[(.*?)\]", chupa_manifest, re.S)
    if ffi_block is None:
        raise ValueError("engine/chupa/package.blood has no ffi symbols")
    package_symbols = set(re.findall(r'"([^"]+)"', ffi_block.group(1)))
    wrappers = []
    seen = set()
    for folder in package_dirs(root):
        namespace = package_ns[folder.name]
        for path in sorted(folder.glob("*.blood")):
            if path.name == "package.blood":
                continue
            text = path.read_text(encoding="utf-8")
            for match in EXPORT_RE.finditer(text):
                symbol, _ = match.group(1), match.group(2)
                if symbol in seen:
                    raise ValueError(f"duplicate export {symbol}")
                seen.add(symbol)
                if symbol not in package_symbols:
                    raise ValueError(f"{symbol} missing from engine/chupa/package.blood")
                params_text, head_parts, body, _ = parse_export_body(text, match.end() - 1)
                params = []
                for part in split_top(params_text):
                    param_match = re.match(r"^(mut\s+)?(\w+)\s*:\s*(.+)$", part, re.S)
                    if not param_match:
                        raise ValueError(f"{symbol}: bad parameter {part!r}")
                    prefix = param_match.group(1) or ""
                    name = param_match.group(2)
                    kind = qualify_type(" ".join(param_match.group(3).split()), namespace, package_types, type_namespaces)
                    params.append(f"{prefix}{name}: {kind}")
                returns = ""
                needs = None
                requires = None
                for kind, value in head_parts:
                    if kind == "returns":
                        returns = qualify_type(value, namespace, package_types, type_namespaces)
                    elif kind == "needs":
                        needs = value
                    elif kind == "requires":
                        requires = value
                body = body.strip()
                provide = re.search(r"^provide\s*\{([^}]*)\}\s*\{(.*)\}$", body, re.S)
                if provide:
                    provided = qualify_service_list(provide.group(1), namespace, service_ns)
                    call = provide.group(2).strip()
                else:
                    provided = None
                    call = body
                call_match = re.match(r"^(?:return\s+)?([A-Za-z_][\w.]*)\s*\(", call)
                if not call_match:
                    raise ValueError(f"{symbol}: unsupported body {call[:60]!r}")
                helper = call_match.group(1)
                if "." not in helper:
                    call = call.replace(helper, f"{namespace}.{helper}", 1)
                signature = f"pub fn abi_{symbol[len('chupa_blood_'):]}({', '.join(params)})"
                if returns:
                    signature += f" -> {returns}"
                if requires is not None:
                    signature += f"\n    requires {requires}"
                if needs is not None:
                    signature += f"\n    needs {{ {qualify_service_list(needs, namespace, service_ns)} }}"
                if provided is not None:
                    body_text = f"provide {{ {provided} }} {{\n        {call}\n    }}"
                else:
                    body_text = call
                wrappers.append(f"@export(\"{symbol}\")\n{signature} {{\n    {body_text}\n}}")
    header = (
        "namespace chupa.engine\n\n"
        "// Generated by tools/engine_abi.py. Do not edit by hand.\n"
        "// Root-package wrappers keep the frozen C ABI symbols while calling each\n"
        "// subpackage's plain Blood helper. Regenerate with --update.\n"
    )
    return header + "\n" + "\n\n".join(sorted(wrappers)) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true")
    group.add_argument("--update", action="store_true")
    args = parser.parse_args(argv)
    try:
        text = generate(ROOT)
    except (OSError, ValueError) as error:
        print(f"engine ABI: {error}", file=sys.stderr)
        return 1
    target = ROOT / OUTPUT
    if args.update:
        target.write_text(text, encoding="utf-8")
        count = text.count('@export("')
        print(f"engine ABI: wrote {OUTPUT} ({count} wrappers)")
        return 0
    if not target.is_file():
        print(f"engine ABI: {OUTPUT} is missing; run tools/engine_abi.py --update", file=sys.stderr)
        return 1
    if target.read_text(encoding="utf-8") != text:
        print(f"engine ABI: {OUTPUT} is stale; run tools/engine_abi.py --update", file=sys.stderr)
        return 1
    count = text.count('@export("')
    print(f"engine ABI: {count} root C ABI wrappers OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
