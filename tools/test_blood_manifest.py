"""The Blood-to-reference counterpart manifest and drift helper."""

from __future__ import annotations

import json
import subprocess
from pathlib import Path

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
    assert "games/halo/assets/media/v5/bitmap_catalog.blood" in not_extracted
    assert "engine/render/ktx2.blood" in no_c
    assert "games/halo/assets/media/v5/world_spawns.blood" in no_c


def test_accept_updates_stale_pin(tmp_path):
    (tmp_path / "tools").mkdir()
    (tmp_path / "engine").mkdir()
    (tmp_path / "engine/x.c").write_text("one\n")
    (tmp_path / "engine/x.blood").write_text("// x\n")
    pin = blood_manifest.blob_id(tmp_path, "engine/x.c")
    manifest = {
        "version": 1,
        "entries": {
            "engine/x.blood": {
                "kind": "implementation",
                "status": "extracted",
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
    assert updated["entries"]["engine/x.blood"]["pins"]["engine/x.c"] != pin
