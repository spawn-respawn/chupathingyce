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
    shutil.copytree(ROOT / "engine", tmp_path / "engine")
    tools = tmp_path / "tools"
    tools.mkdir()
    for script in ("__init__.py", "console_build.py", "engine_build.py", "ninja_syntax.py", "source_layout.py"):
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
        subprocess.run([cc, "-std=c11", "-Iengine", str(ROOT / fixture),
                        "build/engine/libchupa_engine.a", *math_lib, "-o", str(executable)], cwd=tmp_path,
                       check=True, timeout=60)
        subprocess.run([str(executable)], cwd=tmp_path, check=True, timeout=30)

    # Opt in when native SDL is available. Still no Halo files in this checkout.
    prefix = os.environ.get("CHUPA_TEST_SDL_PREFIX")
    if prefix:
        shutil.copytree(ROOT / "games/room_demo", tmp_path / "games/room_demo")
        vulkan = sys.platform == "linux" and os.environ.get("CHUPA_TEST_VULKAN") == "1"
        if sys.platform == "darwin" or vulkan:
            stb = Path("port/third_party/stb/stb_image.h")
            (tmp_path / stb.parent).mkdir(parents=True)
            shutil.copy2(ROOT / stb, tmp_path / stb)
        subprocess.run([sys.executable, "configure.py", "--engine-only", "--room-sdl-prefix", prefix,
                        *(["--room-vulkan"] if vulkan else [])],
                       cwd=tmp_path, check=True, timeout=60, env={**os.environ, "CC": f'"{cc}"', "AR": f'"{ar}"'})
        subprocess.run([ninja, "room-demo"], cwd=tmp_path, check=True, timeout=60)
        command = ["build/room_demo/chupa-room", "--smoke"]
        env = {**os.environ, "SDL_VIDEODRIVER": "dummy"}
        subprocess.run(command, cwd=tmp_path, check=True, timeout=30, env=env)
        if vulkan or (sys.platform == "darwin" and os.environ.get("CHUPA_TEST_METAL") == "1"):
            for mode in ("--gpu-smoke", "--animation-smoke"):
                subprocess.run([command[0], mode], cwd=tmp_path, check=True, timeout=30)
        (tmp_path / "games/room_demo/assets/room.txt").write_text("300 70 invalid")
        rejected = subprocess.run(command, cwd=tmp_path, check=False, timeout=30, env=env, capture_output=True, text=True)
        assert rejected.returncode == 1 and "cannot load room geometry" in rejected.stderr
