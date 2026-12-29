"""Standalone native-state pilots; no Halo executable, assets, audio or display."""

import os
import shlex
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OBJECTS = ('tools/tests/pilot/object_store.c', 'engine/memory/block_pool.c')
CHECKPOINT = ('engine/serialization/datum_checkpoint.c', 'engine/serialization/crc32.c')


POOLS = (*CHECKPOINT, 'engine/state/registry.c', 'engine/serialization/schema.c',
         'source/game/state/simulation_pools.c')

FIXTURES = [
    ('modern_media', ('engine/assets/asset_source.c', 'engine/assets/media.c',
                      'port/linux/game/modern_media.c', 'port/linux/game/media_catalog.c')),
    ('datum', ('engine/memory/arena.c', *CHECKPOINT)),
    ('device_groups', POOLS),
    ('simulation_pools', POOLS),
    ('object_store', OBJECTS),
    ('script_frames', ('source/game/state/script_frames.c',)),
    ('map_arrays', ('source/game/state/map_arrays.c', 'engine/memory/arena.c')),
    ('live_objects', ('source/game/state/live_objects.c', 'engine/memory/block_pool.c')),
    ('world_checkpoint', (*OBJECTS, *POOLS, 'tools/tests/pilot/world_checkpoint.c')),
]


def test_native_state(tmp_path):
    for fixture, sources in FIXTURES:
        run_fixture(tmp_path, fixture, sources)


def run_fixture(tmp_path, fixture, sources):
    executable = tmp_path / fixture
    flags = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if os.getenv('CHUPA_SANITIZE') else []
    subprocess.run([*shlex.split(os.getenv('CC', 'cc')), '-std=c11', '-Wall', '-Wextra', '-Werror',
                    *flags, '-Iengine', f'tools/tests/{fixture}_test.c', 'engine/entities/datum.c',
                    *sources, '-o', executable], cwd=ROOT, check=True, timeout=60)
    subprocess.run([executable], cwd=tmp_path, check=True, timeout=15)
