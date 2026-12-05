"""Halo's normalized BSP materials can produce native mesh buffers without D3D8."""

import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]


def test_native_bsp_mesh(tmp_path):
    cc = shutil.which("clang")
    if not cc:
        pytest.skip("clang required")
    executable = tmp_path / "native_bsp_mesh_test"
    subprocess.run(
        [cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-ffast-math",
         "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
         "-Iengine", "tools/tests/native_bsp_mesh_test.c",
         "games/halo/structures/native_bsp_mesh.c", "-o", str(executable)],
        cwd=ROOT, check=True, timeout=30,
    )
    subprocess.run([executable], check=True, timeout=30)
