"""Manifest selection, disabled-source removal, settings and dispatcher contracts."""
import json
import shutil
import subprocess
from pathlib import Path
from types import SimpleNamespace
from unittest import SkipTest, TestCase

import tools.features as features
from tools import linux_build, source_layout

ROOT = Path(__file__).resolve().parents[1]


def compiler():
    cc = shutil.which("clang")
    if not cc:
        raise SkipTest("clang required")
    assert cc is not None
    return cc


def test_selection(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    feature_root = tmp_path / features.FEATURES_DIR
    alpha = feature_root / "alpha"
    alpha.mkdir(parents=True)
    (alpha / "feature.json").write_text(json.dumps({
        "name": "alpha", "order": 20, "settings": "settings.inc"
    }))
    (alpha / "settings.inc").write_text("")
    (alpha / "alpha.c").write_text("")
    beta = feature_root / "beta"
    beta.mkdir()
    (beta / "feature.json").write_text(json.dumps({
        "name": "beta", "order": 10, "extension": False
    }))
    (beta / "beta.c").write_text("")

    selected = features.defines(SimpleNamespace(feature_alpha=True, feature_beta=True))
    assert selected == [
        "-DHALO_FEATURE_BETA", "-DHALO_FEATURE_ALPHA",
        "-DHALO_EXTENSION_1=alpha", "-DHALO_FEATURE_SETTINGS_1=alpha",
    ]
    assert features.defines(SimpleNamespace(feature_alpha=False, feature_beta=False)) == []
    assert features.excluded_sources(SimpleNamespace()) == {
        "source/features/alpha/alpha.c", "source/features/beta/beta.c"
    }
    config = {"game": {"root": "source"}}
    assert not any("source/features/" in str(path) for path in linux_build.game_sources(config))
    on = linux_build.game_sources(config, SimpleNamespace(feature_alpha=True, feature_beta=True))
    assert Path("source/features/alpha/alpha.c") in on
    assert Path("source/features/beta/beta.c") in on


def test_bot_feature_selection():
    selected = features.defines(SimpleNamespace(feature_bots=True))
    assert selected == [
        "-DHALO_FEATURE_BOTS", "-DHALO_EXTENSION_1=bots",
        "-DHALO_FEATURE_SETTINGS_1=bots",
    ]
    assert features.defines(SimpleNamespace(feature_bots=False)) == []
    config = {"game": {"root": "source"}}
    enabled = linux_build.game_sources(config, SimpleNamespace(feature_bots=True))
    disabled = linux_build.game_sources(config, SimpleNamespace(feature_bots=False))
    assert Path("source/features/bots/bots.c") in enabled
    assert not any("source/features/bots/" in str(path) for path in disabled)


def test_source_ownership():
    shared = set(source_layout.halo_sources())
    native = source_layout.halo_port_game_sources("port/linux/game")
    engine = set(source_layout.engine_sources())
    assert len(native) == len({path.name for path in native})
    assert shared.isdisjoint(native)
    assert Path("source/tag_files/tag_groups.c") in shared
    for path in ("source/cache/cache_files.c",
                 "source/cache/cache_files_decompress_windows.c",
                 "source/cache/xbox_texture_cache.c",
                 "source/cache/xbox_sound_cache.c",
                 "source/bitmaps/bitmap_group.c"):
        assert Path(path) in shared and Path(path) not in engine
    assert Path("port/linux/game/tag_schema_groups.c") in native
    assert Path("port/linux/game/ce_map_checks.c") in native
    assert Path("port/linux/game/mcc_cache_format.c") in native
    assert Path("port/linux/game/coop_progress.c") in native
    assert Path("port/linux/game/forge.c") in native
    assert Path("port/linux/game/lobby_screen.c") in native
    assert Path("port/linux/game/menu_functions.c") in native
    assert Path("port/linux/game/map_share_client.c") in native
    assert Path("port/linux/game/lua_scripting.c") in native
    assert Path("port/linux/game/stubbs_mode.c") in native
    assert Path("port/linux/game/host_rules.c") in native
    assert Path("port/linux/game/game_stats.c") in native
    assert Path("port/linux/game/network_distributed.c") in native
    assert Path("port/linux/game/tag_validate.c") in native
    assert Path("source/memory/byte_queue.c") in shared & engine
    assert Path("source/platform/sdl_host.c") not in shared | engine


def test_halo_host_ownership():
    # Explicit C11 targets only: neither guest units nor port-wide auto-discovery.
    implicit = set(source_layout.halo_sources()) | set(source_layout.halo_semantics_inputs())
    implicit.update(source_layout.halo_port_game_sources("port/linux/game"))
    for root in source_layout.HALO_HOST_ROOTS:
        assert any(root.glob("*.c"))
        for path in root.rglob("*"):
            if path.suffix not in {".c", ".h", ".inl"}:
                continue
            assert path not in implicit
            assert "halo_chupa/" not in path.read_text(), path


def test_drop_in(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    module = Path("source/features/experiment")
    module.mkdir(parents=True)
    (module / "feature.json").write_text(json.dumps({"name": "experiment", "settings": "settings.inc"}))
    (module / "settings.inc").write_text("")
    (module / "experiment.c").write_text("")
    assert features.defines(SimpleNamespace(feature_experiment=True)) == [
        "-DHALO_FEATURE_EXPERIMENT", "-DHALO_EXTENSION_1=experiment",
        "-DHALO_FEATURE_SETTINGS_1=experiment",
    ]
    assert features.excluded_sources(SimpleNamespace()) == {str(module / "experiment.c")}
    assert features.excluded_sources(SimpleNamespace(feature_experiment=True)) == set()
    (module / "feature.json").write_text('{"name": "wrong"}')
    with TestCase().assertRaisesRegex(ValueError, "directory"):
        features.discover()


def test_bad_manifest(tmp_path):
    module = tmp_path / "bad"
    module.mkdir()
    (module / "feature.json").write_text("not json")
    with TestCase().assertRaisesRegex(ValueError, "cannot read"):
        features.discover(tmp_path)
    (module / "feature.json").write_text('{"name": "bad", "default": "false"}')
    with TestCase().assertRaisesRegex(ValueError, "boolean"):
        features.discover(tmp_path)


def test_dispatcher(tmp_path):
    # Stand-ins for cseries types, not the game's Xbox ABI: only the dispatcher
    # is under test; platform builds compile it with the real game headers.
    (tmp_path / "cseries.h").write_text(
        "#pragma once\n#include <stddef.h>\n#include <wchar.h>\n"
        "typedef int boolean; typedef float real;\n"
        "#define TRUE 1\n#define FALSE 0\n#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))\n")
    executable = tmp_path / "dispatch_test"
    subprocess.run([compiler(), "-std=gnu89", "-Wall", "-Wextra", "-Werror", "-I", str(tmp_path),
                    "-I", str(ROOT / "source"), "-DHALO_EXTENSION_1=first", "-DHALO_EXTENSION_2=second",
                    str(ROOT / "source/extensions/extension_dispatch.c"),
                    str(ROOT / "tools/tests/extension_dispatch_test.c"), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
    empty = tmp_path / "empty.c"
    empty.write_text('''
#include "extensions/extension_api.h"
#include <assert.h>
int main(void) {
    boolean result = TRUE, reset = TRUE;
    void *proc = (void *)1;
    assert(halo_extensions_count() == 0);
    assert(!halo_extensions_active_ruleset());
    assert(!halo_extensions_should_end_game(&result) && result);
    assert(!halo_extensions_suppress_network_state());
    assert(!halo_extensions_suppress_game_report());
    assert(halo_extensions_can_collect_items(0));
    assert(halo_extensions_damage_multiplier(0, 0) == 1.f);
    assert(!halo_extensions_input_captured());
    assert(!halo_extensions_editor_director_camera(0, &proc, &reset));
    assert(!proc && !reset);
    halo_extensions_objects_placed();
    halo_extensions_update_player_controllers();
    halo_extensions_end_tick();
    return 0;
}
''')
    subprocess.run([compiler(), "-std=gnu89", "-Wall", "-Wextra", "-Werror", "-I", str(tmp_path),
                    "-I", str(ROOT / "source"), str(ROOT / "source/extensions/extension_dispatch.c"),
                    str(empty), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


def test_world_geometry_dispatcher(tmp_path):
    (tmp_path / "cseries.h").write_text(
        "#pragma once\n#include <stddef.h>\n#include <wchar.h>\n"
        "typedef int boolean; typedef float real;\n"
        "#define TRUE 1\n#define FALSE 0\n#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))\n")
    executable = tmp_path / "geometry_dispatch_test"
    subprocess.run([compiler(), "-std=gnu89", "-Wall", "-Wextra", "-Werror", "-I", str(tmp_path),
                    "-I", str(ROOT / "source"), "-DHALO_EXTENSION_1=first", "-DHALO_EXTENSION_2=second",
                    str(ROOT / "source/extensions/extension_dispatch.c"),
                    str(ROOT / "tools/tests/world_geometry_dispatch_test.c"), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


def test_settings_sections(tmp_path):
    import tomllib

    from tools.test_port_config import Case, build, value_lines

    # The port config fixture searches its temporary include root.
    feature_settings = tmp_path / "source/features/experiment/settings.inc"
    feature_settings.parent.mkdir(parents=True)
    feature_settings.write_text(
        '{ "experiment.enabled", _config_boolean, "false", NULL, _environment_value, _platform_desktop, "test" },\n')
    program = build(compiler(), "desktop", tmp_path, ["-DHALO_FEATURE_SETTINGS_1=experiment"])
    case = Case(program, tmp_path / "settings")
    values, _ = case.get("experiment.enabled", "display.fullscreen")
    assert values == {"experiment.enabled": "false", "display.fullscreen": "false"}
    config = case.text()
    assert "experiment" in tomllib.loads(config)
    assert value_lines(config.split("[experiment]", 1)[1].split("\\n[", 1)[0], "enabled")[1] == ["# enabled = false"]
