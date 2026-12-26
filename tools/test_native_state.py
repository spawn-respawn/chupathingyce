"""Standalone native-state pilots; no Halo executable, assets, audio or display."""

import os
import shlex
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OBJECTS = ('tools/tests/pilot/object_store.c', 'source/memory/block_pool.c')
CHECKPOINT = ('source/serialization/datum_checkpoint.c', 'source/serialization/crc32.c')


POOLS = (*CHECKPOINT, 'source/state/registry.c', 'source/serialization/schema.c',
         'source/game/state/simulation_pools.c')

FIXTURES = [
    ('modern_media', ('source/assets/asset_source.c', 'source/assets/media.c',
                      'port/linux/game/modern_media.c', 'port/linux/game/media_catalog.c')),
    ('datum', ('source/memory/arena.c', *CHECKPOINT)),
    ('device_groups', POOLS),
    ('simulation_pools', POOLS),
    ('object_store', OBJECTS),
    ('script_frames', ('source/game/state/script_frames.c',)),
    ('map_arrays', ('source/game/state/map_arrays.c', 'source/memory/arena.c')),
    ('live_objects', ('source/game/state/live_objects.c', 'source/memory/block_pool.c')),
    ('world_checkpoint', (*OBJECTS, *POOLS, 'tools/tests/pilot/world_checkpoint.c')),
]


def test_native_state(tmp_path):
    for fixture, sources in FIXTURES:
        run_fixture(tmp_path, fixture, sources)


def run_fixture(tmp_path, fixture, sources):
    executable = tmp_path / fixture
    flags = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if os.getenv('CHUPA_SANITIZE') else []
    subprocess.run([*shlex.split(os.getenv('CC', 'cc')), '-std=c11', '-Wall', '-Wextra', '-Werror',
                    *flags, '-Isource', f'tools/tests/{fixture}_test.c', 'source/entities/datum.c',
                    *sources, '-o', executable], cwd=ROOT, check=True, timeout=60)
    subprocess.run([executable], cwd=tmp_path, check=True, timeout=15)
