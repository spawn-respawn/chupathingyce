#!/usr/bin/env python3
"""Generate the C ABI connector header for the chupa.engine Blood package.

The header is emitted by the Blood compiler from the package's root @export
wrappers, so C game modules call the same Blood-owned ABI the engine uses.
"""
from __future__ import annotations

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
from tools.blood_build import blood_target  # noqa: E402


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("--output", required=True)
    parser.add_argument("--target", default=None)
    args = parser.parse_args(argv)
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    target = args.target or blood_target()
    with tempfile.TemporaryDirectory(prefix="chupa-header-") as temporary:
        archive = Path(temporary) / "libchupa_engine.a"
        command = [
            "blood", "build", "chupa.engine", "--emit", "staticlib", "--release",
            f"--target={target}", "--rt-prefix=chupa_engine",
            "--emit-header", str(output.resolve()), "-o", str(archive),
        ]
        try:
            subprocess.run(command, cwd=ROOT, check=True, timeout=240)
        except (OSError, subprocess.CalledProcessError) as error:
            print(f"engine header: {error}", file=sys.stderr)
            return 1
    if not output.is_file():
        print(f"engine header: {output} was not generated", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
