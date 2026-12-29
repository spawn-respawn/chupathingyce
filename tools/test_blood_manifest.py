"""The Blood-to-reference counterpart manifest and drift helper."""

from __future__ import annotations

import json
from pathlib import Path

import pytest

from tools import blood_manifest

ROOT = Path(__file__).resolve().parent.parent


def test_manifest_covers_every_blood_file():
    data = json.loads((ROOT / "tools/blood_manifest.json").read_text())
    assert set(data["entries"]) == blood_manifest.blood_files(ROOT)


def test_manifest_check_is_clean():
    assert blood_manifest.check(ROOT) == 0


def test_entries_have_pins_for_every_reference():
    entries = blood_manifest.load(ROOT)["entries"]
    for blood, entry in entries.items():
        refs = blood_manifest.references(entry)
        assert set(entry["pins"]) == set(refs), blood
        for reference in refs:
            assert (ROOT / reference).is_file(), (blood, reference)
        for pin in entry["pins"].values():
            assert len(pin) in (40, 64) and all(c in "0123456789abcdef" for c in pin), (blood, pin)


def test_not_extracted_and_no_c_reference_classification():
    entries = blood_manifest.load(ROOT)["entries"]
    not_extracted = [b for b, e in entries.items() if e["status"] == "not-extracted"]
    no_c = [b for b, e in entries.items() if e["status"] == "no-c-reference"]
    assert "engine/assets/media_catalog.blood" in not_extracted
    assert "engine/simulation/loop.blood" in not_extracted
    assert "source_blood/port/linux/game/v5/bitmap_catalog.blood" in not_extracted
    assert "engine/render/ktx2.blood" in no_c
    assert "source_blood/port/linux/game/v5/world_spawns.blood" in no_c


def test_sound_manager_migration_is_partial_and_not_in_production():
    entry = blood_manifest.load(ROOT)["entries"]["source_blood/sound/sound_manager.blood"]
    assert entry["status"] == "not-extracted"
    migration = entry["migration"]
    assert migration["policy_extraction"] == "partial"
    assert migration["implementation"] == "partial"
    assert migration["differential_verification"] == "partial"
    assert migration["production_integration"] == "none"
    assert "voice prioritization" in migration["scope"].lower()
    assert "playback" in migration["scope"].lower()
    assert migration["differential_tests"] == ["tools/test_blood_sound_manager.py"]


@pytest.mark.parametrize(("fields", "problem"), [
    ({"policy_extraction": "extracted"}, "migration.policy_extraction"),
    ({"implementation": True}, "migration.implementation"),
    ({"differential_verification": "passed"}, "migration.differential_verification"),
    ({"production_integration": None}, "migration.production_integration"),
    ({"implementation": "partial"}, "migration.scope"),
    ({"differential_verification": "complete"}, "migration.differential_tests"),
    ({"differential_tests": ["x.blood"]}, "migration.differential_tests"),
    ({"differential_verification": "complete", "differential_tests": ["missing.py"]}, "missing.py"),
    ({"differential_verification": "complete", "differential_tests": ["../x.py"]}, "../x.py"),
    ({"production": "complete"}, "unknown migration field"),
])
def test_check_rejects_invalid_migration(tmp_path, capsys, fields, problem):
    (tmp_path / "tools").mkdir()
    (tmp_path / "x.blood").write_text("// x\n")
    migration = dict.fromkeys(blood_manifest.MIGRATION_AXES, "unknown")
    migration.update(fields)
    entry = {"kind": "implementation", "status": "no-c-reference", "migration": migration}
    blood_manifest.save(tmp_path, {"version": 1, "entries": {"x.blood": entry}})
    assert blood_manifest.check(tmp_path) == 1
    assert problem in capsys.readouterr().out


def test_accept_updates_stale_pin(tmp_path):
    (tmp_path / "tools").mkdir()
    (tmp_path / "engine").mkdir()
    (tmp_path / "engine/x.c").write_text("one\n")
    (tmp_path / "engine/x.blood").write_text("// x\n")
    (tmp_path / "tools/test_x.py").write_text("# differential test\n")
    migration = {
        "policy_extraction": "unknown",
        "implementation": "complete",
        "differential_verification": "partial",
        "production_integration": "none",
        "scope": "Only initialization has differential coverage.",
        "differential_tests": ["tools/test_x.py"],
    }
    pin = blood_manifest.blob_id(tmp_path, "engine/x.c")
    manifest = {
        "version": 1,
        "entries": {
            "engine/x.blood": {
                "kind": "implementation",
                "status": "extracted",
                "migration": migration,
                "c_reference": ["engine/x.c"],
                "reference": [],
                "pins": {"engine/x.c": pin},
            }
        },
    }
    (tmp_path / "tools/blood_manifest.json").write_text(json.dumps(manifest))
    assert blood_manifest.check(tmp_path) == 0

    (tmp_path / "engine/x.c").write_text("two\n")
    assert blood_manifest.check(tmp_path) == 1
    assert blood_manifest.accept(tmp_path, ["engine/x.blood"]) == 0
    assert blood_manifest.check(tmp_path) == 0
    updated = json.loads((tmp_path / "tools/blood_manifest.json").read_text())
    entry = updated["entries"]["engine/x.blood"]
    assert entry["migration"] == migration
    assert entry["pins"] == {"engine/x.c": blood_manifest.blob_id(tmp_path, "engine/x.c")}
    assert entry["pins"]["engine/x.c"] != pin
