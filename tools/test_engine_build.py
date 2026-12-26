"""Build and link a reusable engine consumer in a checkout without Halo."""

import os
import shutil
import subprocess
import sys
from pathlib import Path
from unittest import SkipTest

ROOT = Path(__file__).resolve().parents[1]


def test_engine_build_without_halo(tmp_path):
    cc = shutil.which("clang")
    ar = shutil.which("ar")
    ninja = shutil.which("ninja")
    if not (cc and ar and ninja):
        raise SkipTest("clang, ar and ninja required")

    shutil.copy2(ROOT / "configure.py", tmp_path)
    shutil.copy2(ROOT / "VERSION", tmp_path)
    shutil.copytree(ROOT / "source", tmp_path / "source")
    (tmp_path / "port/linux/game").mkdir(parents=True)
    shutil.copy2(ROOT / "port/linux/game/content_bytes.h", tmp_path / "port/linux/game/content_bytes.h")
    (tmp_path / "port/linux/src").mkdir(parents=True)
    for name in ("voice_jitter.c", "voice_jitter.h"):
        shutil.copy2(ROOT / "port/linux/src" / name, tmp_path / "port/linux/src" / name)
    tools = tmp_path / "tools"
    tools.mkdir()
    for script in ("__init__.py", "blood_build.py", "console_build.py", "engine_build.py", "modules.py",
                   "modules.txt", "ninja_syntax.py", "source_layout.py", "version.py"):
        shutil.copy2(ROOT / "tools" / script, tools)

    subprocess.run([sys.executable, "configure.py", "--engine-only"], cwd=tmp_path, check=True, timeout=60,
                   env={**os.environ, "CC": f'"{cc}"', "AR": f'"{ar}"'})
    subprocess.run([ninja], cwd=tmp_path, check=True, timeout=60)

    executable = tmp_path / ("engine-test.exe" if os.name == "nt" else "engine-test")
    math_lib = [] if os.name == "nt" else ["-lm"]
    for fixture in ("tools/test_surface_navigation_jobs.c", "tools/tests/bc_decode_test.c",
                    "tools/tests/texel_decode_test.c", "tools/tests/convex_clip_test.c",
                    "tools/tests/ima_adpcm_test.c",
                    "tools/tests/engine_foundation_test.c", "tools/tests/engine_services_test.c",
                    "tools/tests/asset_loader_test.c", "tools/tests/engine_serialization_math_test.c",
                    "tools/tests/engine_view_geometry_test.c", "tools/tests/engine_runtime_split_test.c",
                    "tools/tests/engine_math_runtime_test.c", "tools/tests/scene3_test.c",
                    "tools/tests/submission3_test.c", "tools/tests/pose_test.c",
                    "tools/tests/entity_snapshot_test.c", "tools/tests/datum_test.c"):
        subprocess.run([cc, "-std=c11", "-Isource", str(ROOT / fixture),
                        "build/source/libchupa_engine.a", *math_lib, "-o", str(executable)], cwd=tmp_path,
                       check=True, timeout=60)
        subprocess.run([str(executable)], cwd=tmp_path, check=True, timeout=30)
