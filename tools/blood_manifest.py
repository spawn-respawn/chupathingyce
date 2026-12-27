#!/usr/bin/env python3
"""Reference manifest and drift checker for Blood implementations.

Each entry maps a ``.blood`` implementation to the C/header files (and, where
there is no direct C counterpart, Python references) it is maintained against.
A pin is the git blob id of each reference file at the last reviewed state.

    python3 tools/blood_manifest.py check
    python3 tools/blood_manifest.py list --not-extracted
    python3 tools/blood_manifest.py review [blood-or-reference ...]
    python3 tools/blood_manifest.py accept <blood-or-reference> ...

``status`` classifies the kind and C reference location only. An implementation's
optional ``migration`` records four independent review judgments:

* ``policy_extraction``: behavior isolated from host/runtime dependencies.
* ``implementation``: behavior implemented in Blood.
* ``differential_verification``: behavior compared against the reference by tests.
* ``production_integration``: behavior routed through Blood in production.

An omitted migration is unassessed. Each axis is unknown (unassessed), none,
partial or complete relative to the whole module. Describe partial claims in
``scope`` and cite repository-relative ``differential_tests`` for partial or
complete verification. These are evidence paths, not pinned references.

``accept`` records the current blob hashes after the referenced change has been
reviewed and the Blood implementation/tests updated. It never runs tests or
changes migration judgments.
"""

from __future__ import annotations

import argparse
import collections
import difflib
import json
import subprocess
import sys
from collections.abc import Iterable, Sequence
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = Path("tools/blood_manifest.json")
STATUSES = ("extracted", "not-extracted", "no-c-reference", "package", "test")
KINDS = ("implementation", "package", "test")
MIGRATION_AXES = ("policy_extraction", "implementation", "differential_verification", "production_integration")
MIGRATION_STATES = ("unknown", "none", "partial", "complete")


def load(root: Path = ROOT) -> dict:
    with (Path(root) / MANIFEST).open(encoding="utf-8") as f:
        data = json.load(f)
    if not isinstance(data, dict) or data.get("version") != 1 or not isinstance(data.get("entries"), dict):
        raise ValueError(f"{MANIFEST}: expected version 1 with an 'entries' object")
    return data


def save(root: Path, data: dict) -> None:
    path = Path(root) / MANIFEST
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def git(*args: str, root: Path = ROOT, input_bytes: bytes | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(["git", *args], cwd=root, input=input_bytes, capture_output=True)


def blob_id(root: Path, path: str) -> str:
    result = git("hash-object", "--", path, root=root)
    if result.returncode != 0:
        raise RuntimeError(f"git hash-object {path}: {result.stderr.decode(errors='replace').strip()}")
    return result.stdout.decode().strip()


def blood_files(root: Path = ROOT) -> set[str]:
    """Tracked and untracked, non-ignored .blood files in the checkout."""
    result = git("ls-files", "--cached", "--others", "--exclude-standard", "--", "*.blood", root=root)
    if result.returncode == 0:
        return {p for p in result.stdout.decode().splitlines() if p.endswith(".blood")}
    skip = {".git", "build", ".venv", "__pycache__"}
    return {p.relative_to(root).as_posix() for p in Path(root).rglob("*.blood")
            if not any(part in skip for part in p.relative_to(root).parts)}


def references(entry: dict) -> list[str]:
    return list(dict.fromkeys([*entry.get("c_reference", []), *entry.get("reference", [])]))


def computed_status(entry: dict) -> str:
    kind = entry.get("kind")
    if kind == "package":
        return "package"
    if kind == "test":
        return "test"
    c_refs = list(entry.get("c_reference", []))
    if c_refs:
        return "extracted" if all(p.startswith("engine/") for p in c_refs) else "not-extracted"
    return "no-c-reference"


def migration_problems(root: Path, entry: dict) -> Iterable[str]:
    if "migration" not in entry:
        return
    migration = entry["migration"]
    if entry.get("kind") != "implementation" or not isinstance(migration, dict):
        yield "migration must be an object on an implementation entry"
        return
    for key in sorted(migration.keys() - {*MIGRATION_AXES, "scope", "differential_tests"}):
        yield f"unknown migration field {key!r}"
    for axis in MIGRATION_AXES:
        if migration.get(axis) not in MIGRATION_STATES:
            yield f"migration.{axis} must be one of {', '.join(MIGRATION_STATES)}"
    if "scope" in migration or any(migration.get(axis) == "partial" for axis in MIGRATION_AXES):
        scope = migration.get("scope")
        if not isinstance(scope, str) or not scope.strip():
            yield "migration.scope must describe partial coverage"
    yield from differential_test_problems(root, migration)


def differential_test_problems(root: Path, migration: dict) -> Iterable[str]:
    tests = migration.get("differential_tests", [])
    if not isinstance(tests, list):
        yield "migration.differential_tests must be a list"
        return
    verified = migration.get("differential_verification") in ("partial", "complete")
    if verified and not tests:
        yield "partial or complete verification requires migration.differential_tests"
    elif tests and not verified:
        yield "migration.differential_tests requires partial or complete verification"
    for path in tests:
        if (not isinstance(path, str) or Path(path).is_absolute()
                or ".." in Path(path).parts or not (root / path).is_file()):
            yield f"migration.differential_tests: expected an existing repository-relative file, got {path!r}"


def check(root: Path = ROOT) -> int:
    root = Path(root)
    try:
        data = load(root)
    except (OSError, ValueError) as error:
        print(f"blood manifest: {error}", file=sys.stderr)
        return 1
    entries: dict[str, dict] = data["entries"]
    problems: list[str] = []
    stale: list[tuple[str, str, str, str]] = []
    present = blood_files(root)
    for path in sorted(present - set(entries)):
        problems.append(f"{path} has no manifest entry")
    for path in sorted(set(entries) - present):
        problems.append(f"{path} is listed in the manifest but is not in the tree")
    for blood, entry in sorted(entries.items()):
        if not isinstance(entry, dict):
            problems.append(f"{blood}: entry must be an object")
            continue
        kind = entry.get("kind")
        if kind not in KINDS:
            problems.append(f"{blood}: unknown kind {kind!r}")
        problems.extend(f"{blood}: {problem}" for problem in migration_problems(root, entry))
        status = entry.get("status")
        if status not in STATUSES:
            problems.append(f"{blood}: unknown status {status!r}")
        else:
            expected_status = computed_status(entry)
            if status != expected_status:
                problems.append(f"{blood}: status is {status}, expected {expected_status}")
        if not (root / blood).is_file():
            problems.append(f"{blood}: Blood file is missing")
        expected_refs = references(entry)
        pins = entry.get("pins", {})
        if set(expected_refs) != set(pins):
            problems.append(f"{blood}: pins must match c_reference + reference")
        for path in expected_refs:
            ref = root / path
            if not ref.is_file():
                problems.append(f"{blood}: reference {path} is missing")
                continue
            try:
                current = blob_id(root, path)
            except RuntimeError as error:
                problems.append(str(error))
                continue
            if pins.get(path) != current:
                stale.append((blood, path, pins.get(path, "?"), current))
    counts = collections.Counter(entry.get("status", "?") for entry in entries.values())
    if problems:
        for problem in problems:
            print(f"ERROR {problem}")
    if stale:
        for blood, path, old, new in stale:
            print(f"STALE {blood} <- {path} (pinned {old[:12]}, now {new[:12]})")
        print("review: python3 tools/blood_manifest.py review")
        print("after updating Blood/tests: python3 tools/blood_manifest.py accept <blood-file>")
    if problems or stale:
        print(f"blood manifest: {len(problems)} problem(s), {len(stale)} stale reference(s)")
        return 1
    summary = ", ".join(f"{count} {status}" for status, count in sorted(counts.items()))
    print(f"blood manifest: {len(entries)} files OK ({summary})")
    return 0


def _resolve(root: Path, entries: dict[str, dict], targets: Iterable[str]) -> list[str]:
    """Expand blood paths or reference paths to manifest Blood paths."""
    blood_paths = list(entries)
    selected: list[str] = []
    for target in targets:
        target = target.replace("\\", "/").lstrip("./")
        if target in entries:
            selected.append(target)
            continue
        matches = [b for b in blood_paths if target in references(entries[b])]
        if not matches:
            matches = [b for b in blood_paths if Path(b).name == target]
        if not matches:
            raise SystemExit(f"blood manifest: no entry for {target}")
        selected.extend(matches)
    return list(dict.fromkeys(selected))


def accept(root: Path, targets: Sequence[str], all_entries: bool = False) -> int:
    root = Path(root)
    data = load(root)
    entries: dict[str, dict] = data["entries"]
    if all_entries:
        selected = list(entries)
    elif targets:
        selected = _resolve(root, entries, targets)
    else:
        raise SystemExit("accept needs at least one blood/reference path or --all")
    updated = 0
    for blood in selected:
        entry = entries[blood]
        entry["status"] = computed_status(entry)
        pins = entry.setdefault("pins", {})
        for path in references(entry):
            if not (root / path).is_file():
                raise SystemExit(f"blood manifest: reference {path} for {blood} is missing")
            current = blob_id(root, path)
            if pins.get(path) != current:
                pins[path] = current
                updated += 1
                print(f"pinned {blood} <- {path} {current[:12]}")
        # drop pins for removed references
        for path in list(pins):
            if path not in references(entry):
                del pins[path]
                updated += 1
    save(root, data)
    print(f"blood manifest: {updated} pin(s) updated across {len(selected)} entr{'y' if len(selected) == 1 else 'ies'}")
    return 0


def review(root: Path, targets: Sequence[str]) -> int:
    root = Path(root)
    data = load(root)
    entries: dict[str, dict] = data["entries"]
    selected = _resolve(root, entries, targets) if targets else list(entries)
    shown = 0
    for blood in selected:
        entry = entries[blood]
        for path in references(entry):
            old_hash = entry.get("pins", {}).get(path)
            if not old_hash or not (root / path).is_file():
                continue
            if blob_id(root, path) == old_hash:
                continue
            result = git("cat-file", "blob", old_hash, root=root)
            if result.returncode != 0:
                print(f"--- {path} (pinned blob {old_hash[:12]} unavailable)\n+++ {path}")
                shown += 1
                continue
            old = result.stdout.decode("utf-8", "replace").splitlines(keepends=True)
            new = (root / path).read_bytes().decode("utf-8", "replace").splitlines(keepends=True)
            diff = difflib.unified_diff(old, new, fromfile=f"{path}@{old_hash[:12]}", tofile=path)
            text = "".join(diff)
            if text:
                print(f"=== {blood} <- {path}")
                sys.stdout.write(text)
                shown += 1
    if not shown:
        print("blood manifest: no stale references")
    return 0


def list_entries(root: Path, status: str | None, not_extracted: bool, no_c_reference: bool) -> int:
    data = load(root)
    entries: dict[str, dict] = data["entries"]
    for blood, entry in sorted(entries.items()):
        st = entry.get("status")
        if status and st != status:
            continue
        if not_extracted and st != "not-extracted":
            continue
        if no_c_reference and st != "no-c-reference":
            continue
        refs = ", ".join(entry.get("c_reference", [])) or "-"
        extra = ", ".join(entry.get("reference", []))
        line = f"{st:16} {blood:55} c: {refs}" + (f" | refs: {extra}" if extra else "")
        migration = entry.get("migration")
        if isinstance(migration, dict):
            line += " | " + ", ".join(f"{axis}={migration.get(axis, '?')}" for axis in MIGRATION_AXES)
        print(line)
    return 0


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("check", help="verify the manifest and every pinned reference file")
    p_accept = sub.add_parser("accept", help="record current reference hashes after review")
    p_accept.add_argument("targets", nargs="*", help="Blood file or reference path")
    p_accept.add_argument("--all", action="store_true", help="update every entry (after reviewing all changes)")
    p_review = sub.add_parser("review", help="show diffs for stale references")
    p_review.add_argument("targets", nargs="*", help="Blood file or reference path (default: all stale)")
    p_list = sub.add_parser("list", help="list manifest entries")
    p_list.add_argument("--status", choices=STATUSES)
    p_list.add_argument("--not-extracted", action="store_true", help="C reference is outside engine/")
    p_list.add_argument("--no-c-reference", action="store_true", help="new Blood-only module with no C reference")
    args = parser.parse_args(argv)
    if args.command == "check":
        return check()
    if args.command == "accept":
        return accept(ROOT, args.targets, args.all)
    if args.command == "review":
        return review(ROOT, args.targets)
    if args.command == "list":
        return list_entries(ROOT, args.status, args.not_extracted, args.no_c_reference)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
