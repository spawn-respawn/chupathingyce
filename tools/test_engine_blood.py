"""Differentially test the release Blood math archive against portable C."""

import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]


def test_blood_math_differential():
    if sys.platform != "darwin" or __import__("platform").machine() != "arm64":
        pytest.skip("Blood staticlib integration currently targets native macOS arm64")
    if not shutil.which("blood"):
        pytest.skip("Blood v0.0.19 toolchain is not installed")
    cc = shutil.which("clang")
    ninja = shutil.which("ninja")
    if not cc or not ninja:
        pytest.skip("clang and ninja are required")

    subprocess.run([sys.executable, "configure.py", "--engine-only", "--with-blood"],
                   cwd=ROOT, check=True, timeout=60, env=os.environ.copy())
    subprocess.run([ninja, "engine"], cwd=ROOT, check=True, timeout=180)
    executable = ROOT / "build" / "engine" / "blood-math-differential"
    subprocess.run([cc, "-std=c11", "-O2", "-ffp-contract=off", "-Iengine",
                    "tools/tests/blood/math_differential.c", "build/engine/libchupa_engine.a",
                    "-o", str(executable)], cwd=ROOT, check=True, timeout=60)
    subprocess.run([str(executable)], cwd=ROOT, check=True, timeout=60)

    routed = ROOT / "build" / "engine" / "blood-math-routed"
    subprocess.run([cc, "-std=c11", "-O2", "-ffp-contract=off", "-DCHUPA_BLOOD_MATH=1", "-Iengine",
                    "tools/tests/blood/math_differential.c", "build/engine/libchupa_engine.a",
                    "-o", str(routed)], cwd=ROOT, check=True, timeout=60)
    subprocess.run([str(routed)], cwd=ROOT, check=True, timeout=60)

    flags = [cc, "-std=c11", "-O2", "-ffp-contract=off", "-Iengine"]
    reference = executable.with_name("clip-reference.o")
    clip = executable.with_name("clip-differential")
    subprocess.run([*flags, "-Dchupa_convex_clip3=reference_clip", "-c",
                    "engine/math/convex_clip.c", "-o", reference], cwd=ROOT, check=True)
    subprocess.run([*flags, "tools/tests/blood/clip_differential.c", reference,
                    "build/engine/libchupa_engine.a", "-o", clip], cwd=ROOT, check=True)
    subprocess.run([clip], cwd=ROOT, check=True, timeout=60)

    cxx = shutil.which("clang++")
    if not cxx:
        pytest.skip("clang++ is required for the C++ linkage check")
    cpp_executable = ROOT / "build" / "engine" / "blood-math-abi-cpp"
    subprocess.run([cxx, "-std=c++17", "-Iengine", "tools/tests/blood/math_abi_cpp.cpp",
                    "build/engine/libchupa_engine.a", "-o", str(cpp_executable)],
                   cwd=ROOT, check=True, timeout=60)
    subprocess.run([str(cpp_executable)], cwd=ROOT, check=True, timeout=30)
