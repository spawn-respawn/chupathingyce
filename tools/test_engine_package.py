"""Strict reusable Blood engine package and boundary checks."""

from __future__ import annotations

import os
import platform
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import engine_abi, engine_backends, engine_boundaries, engine_fallback  # noqa: E402
from tools.blood_build import blood_target  # noqa: E402
from tools.engine_build import engine_blood_sources, strict_engine_inputs  # noqa: E402


def test_engine_package_depends_on_all_engine_subpackages():
    package = (ROOT / "engine/chupa/package.blood").read_text(encoding="utf-8")
    assert 'name: "chupa.engine"' in package
    assert 'entry: "chupa.engine"' in package
    deps = set(re.findall(r'Dep \{ name: "([^"]+)", source: \.Path \{ path: "([^"]+)"', package))
    subpackages = sorted(
        path.parent.name for path in (ROOT / "engine").glob("*/package.blood")
        if path.parent.name not in ("chupa", "app")
    )
    assert {folder for _, folder in deps} == {f"../{name}" for name in subpackages}
    assert "chupa_engine_abi_version" in package
    facade = (ROOT / "engine/chupa/engine.blood").read_text(encoding="utf-8")
    assert '@export("chupa_engine_abi_version")' in facade
    assert "pub fn capabilities()" in facade


def test_native_consumer_keeps_legacy_halo_out_of_runtime():
    halo = ROOT / "source_blood"

    def dependencies(folder):
        package = (halo / folder / "package.blood").read_text(encoding="utf-8")
        return dict(re.findall(r'Dep \{ name: "([^"]+)", source: \.Path \{ path: "([^"]+)"', package))

    assert dependencies("sound") == {
        "chupa.halo.tags": "../tag_files",
        "chupa.halo.cache": "../cache",
        "chupa.halo.focus": "../camera/focus",
        "chupa_audio_blood": "../../engine/audio",
        "chupa_math_blood": "../../engine/math",
    }
    objects = "objects/storage"
    assert dependencies(objects) == {
        "chupa_entities_blood": "../../../engine/entities",
        "chupa_memory_blood": "../../../engine/memory",
        "chupa_simulation_blood": "../../../engine/simulation",
    }
    assert dependencies("cache") == {"chupa.halo.tags": "../tag_files"}
    assert dependencies("tag_files") == {}
    root = dependencies(".")
    assert "chupa.engine" not in root
    assert root["chupa_audio_blood"] == "../engine/audio"
    assert root["chupa_simulation_blood"] == "../engine/simulation"
    assert root["chupa.app"] == "../engine/app"
    assert root["chupa.macos"] == "../port_blood/macos"
    assert root["chupa.halo.objects"] == objects
    assert root["chupa.halo.classes"] == "sound"
    assert root["chupa.halo.focus"] == "camera/focus"
    assert root["chupa.halo.cache"] == "cache"
    assert root["chupa.halo.tags"] == "tag_files"
    assert root["chupa_halo_banks"] == "port/linux/game/v5"
    for folder in ("cache", "tag_files", objects, "camera/focus"):
        for source in (halo / folder).rglob("*.blood"):
            assert "@export(" not in source.read_text(encoding="utf-8"), source


def test_engine_sources_are_strict_and_include_game_layer_modules():
    sources = [path.as_posix() for path in engine_blood_sources()]
    assert sources, "engine has no Blood sources"
    assert all(path.startswith("engine/") for path in sources)
    assert not any("games/" in path or "source/" in path for path in sources)
    for expected in (
        "engine/chupa/engine.blood",
        "engine/chupa/package.blood",
        "engine/entities/scene.blood",
        "engine/audio/mixer.blood",
        "engine/input/mapping.blood",
        "engine/assets/pipeline.blood",
        "engine/script/vm.blood",
        "engine/script/package.blood",
    ):
        assert expected in sources
    with pytest.raises(ValueError, match="outside engine/"):
        strict_engine_inputs([Path("engine/core/sort.c"), Path("source_blood/game_engine.blood")])
    assert strict_engine_inputs([Path("engine/core/sort.c")]) == [Path("engine/core/sort.c")]


def test_engine_boundaries_backends_and_fallback_checks():
    assert engine_boundaries.main(["--check"]) == 0
    assert engine_backends.main(["--check"]) == 0
    assert engine_fallback.main(["--check"]) == 0
    assert engine_abi.main(["--check"]) == 0


def test_blood_target_override(monkeypatch):
    monkeypatch.setenv("BLOOD_TARGET", "x86_64-unknown-linux-gnu")
    assert blood_target() == "x86_64-unknown-linux-gnu"
    monkeypatch.delenv("BLOOD_TARGET")
    assert blood_target()
    if sys.platform == "darwin":
        assert "apple-macos" in blood_target()


def test_host_kit_compiles(tmp_path):
    cc = shutil.which("clang") or shutil.which("cc")
    if not cc:
        pytest.skip("C compiler required")
    for source in ("engine/platform/host_kit.c", "engine/platform/host_glb.c"):
        target = tmp_path / (Path(source).stem + ".o")
        subprocess.run([cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        f"-I{ROOT / 'engine'}", "-c", str(ROOT / source), "-o", str(target)],
                       cwd=ROOT, check=True, timeout=60)
    for header in ("engine/platform/host_kit.h", "engine/platform/host_audio.h"):
        assert (ROOT / header).is_file()


def test_engine_fallback_report_is_nonempty():
    rows, problems = engine_fallback.collect()
    assert problems == []
    units = [row for row in rows if "file" in row]
    assert len(units) >= 45
    routed = [row for row in units if row["route"]]
    assert len(routed) >= 40
    assert sum(row["fallback_lines"] for row in units) > 5000


@pytest.mark.skipif(
    sys.platform != "darwin" or platform.machine() != "arm64" or not shutil.which("blood"),
    reason="Blood staticlib targets native macOS arm64",
)
def test_engine_only_with_blood_builds_a_strict_archive(tmp_path):
    cc = shutil.which("clang") or shutil.which("cc")
    ar = shutil.which("ar")
    ninja = shutil.which("ninja")
    if not (cc and ar and ninja):
        pytest.skip("clang, ar and ninja required")
    shutil.copy2(ROOT / "configure.py", tmp_path)
    shutil.copytree(ROOT / "engine", tmp_path / "engine")
    shutil.copytree(ROOT / "port" / "third_party" / "stb", tmp_path / "port" / "third_party" / "stb")
    members = sorted(path.relative_to(ROOT).as_posix()
                     for path in (ROOT / "engine").iterdir()
                     if path.is_dir() and (path / "package.blood").is_file())
    (tmp_path / "workspace.blood").write_text(
        "Workspace { members: [" + ", ".join(f'"{member}"' for member in members) + "] }\n",
        encoding="utf-8")
    tools = tmp_path / "tools"
    tools.mkdir()
    for script in ("__init__.py", "blood_build.py", "console_build.py", "engine_build.py",
                   "modules.py", "modules.txt", "ninja_syntax.py", "source_layout.py"):
        shutil.copy2(ROOT / "tools" / script, tools)
    env = {**os.environ, "CC": f'"{cc}"', "AR": f'"{ar}"'}
    subprocess.run([sys.executable, "configure.py", "--engine-only", "--with-blood"],
                   cwd=tmp_path, check=True, timeout=60, env=env)
    lines = (tmp_path / "build.ninja").read_text(encoding="utf-8").splitlines()
    start = next((index for index, line in enumerate(lines)
                  if line.startswith("build build/engine/libchupa_blood.a: ")), None)
    assert start is not None, "engine Blood archive rule missing"
    block = [lines[start]]
    index = start + 1
    while index < len(lines):
        line = lines[index]
        if block[-1].rstrip().endswith("$") or (line[:1].isspace() and line.strip()):
            block.append(line)
            index += 1
        else:
            break
    inputs = " ".join(line.rstrip().rstrip("$") for line in block)
    assert "games/" not in inputs, "engine archive inputs must stay inside engine/"
    assert "engine/chupa/engine.blood" in inputs
    assert "engine/chupa/abi.blood" in inputs
    assert "engine/script/vm.blood" in inputs
    subprocess.run([ninja, "build/engine/libchupa_blood.a"], cwd=tmp_path, check=True, timeout=240, env=env)
    symbols = subprocess.check_output(["nm", "-gU", "build/engine/libchupa_blood.a"], cwd=tmp_path, text=True)
    assert "_chupa_engine_abi_version" in symbols
    assert "_chupa_blood_sim_tick" in symbols
    # A C host kit links against the package archive (host thunks + ABI wrapper).
    probe = tmp_path / "host_probe.c"
    probe.write_text(
        '#include <stdbool.h>\n#include <stdint.h>\n'
        'extern uint32_t chupa_blood_math_lcg32_advance(uint32_t);\n'
        'extern bool chupa_host_core_sort_after(uint64_t, uint64_t, uint64_t, uint64_t);\n'
        'int main(void) { return (chupa_blood_math_lcg32_advance(1u) == 0u) || '
        'chupa_host_core_sort_after(0, 0, 0, 0); }\n', encoding="utf-8")
    executable = tmp_path / "host_probe"
    subprocess.run([cc, "-std=c11", "-Iengine", str(probe),
                    "engine/platform/host_kit.c", "engine/platform/host_glb.c",
                    "engine/platform/world_catalog.c", "engine/assets/asset_source.c",
                    "-DCHUPA_BLOOD_WORLD_CATALOG=1",
                    "build/engine/libchupa_blood.a", "-lm", "-o", str(executable)],
                   cwd=tmp_path, check=True, timeout=120)
    subprocess.run([str(executable)], cwd=tmp_path, check=True, timeout=30)


@pytest.mark.skipif(not shutil.which("blood"), reason="blood compiler not found")
def test_blood_engine_cross_builds_linux_archive(tmp_path):
    archive = tmp_path / "libchupa_engine_linux.a"
    subprocess.run(["blood", "build", "chupa.engine", "--emit", "staticlib", "--release",
                    "--target=x86_64-unknown-linux-gnu", "--rt-prefix=chupa_engine",
                    "-o", str(archive)], cwd=ROOT, check=True, timeout=240)
    symbols = subprocess.check_output(["nm", str(archive)], text=True)
    exported = {line.split()[-1] for line in symbols.splitlines() if " T " in line}
    assert "chupa_blood_sim_tick" in exported
    assert "chupa_engine_abi_version" in exported
    assert len([symbol for symbol in exported if symbol.startswith("chupa_")]) == 191


@pytest.mark.skipif(
    sys.platform != "darwin" or platform.machine() != "arm64" or not shutil.which("blood"),
    reason="Blood tests target native macOS arm64",
)
def test_blood_workspace_tests_pass():
    result = subprocess.run(["blood", "test", "--release"], cwd=ROOT, capture_output=True, text=True, timeout=180)
    assert result.returncode == 0, result.stdout + result.stderr
