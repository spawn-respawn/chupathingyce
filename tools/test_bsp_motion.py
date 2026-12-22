"""Build and exercise engine collision and movement directly with the host C compiler."""
import math
import os
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

if __package__:
    from . import halo_collision
else:
    import halo_collision

ROOT = Path(__file__).resolve().parents[1]


def ramp(slope):
    # One open leaf containing a ramp and a wall. All edges use the forward side.
    leaf = -(1 << 31)
    length = math.hypot(slope, 1)
    tables = [
        [(0, -1, leaf)], [(-slope/length, 0, 1/length, 0), (-1, 0, 0, -2)],
        [(0, 2, 0)], [(0, leaf), (1, leaf+1)], [],
        [(0, 0, 0, 255, 0), (1, 4, 0, 255, 0)], [], [], [(7,)],
    ]
    for i in range(8):
        successor = (i+1) % 4 + 4*(i//4)
        tables[6].append((i, successor, successor, -1, i//4, -1))
    for x, y in [(-8, -8), (8, -8), (8, 8), (-8, 8)]:
        tables[7].append((x, y, x*slope, len(tables[7])))
    for y, z in [(-8, -8), (-8, 8), (8, 8), (8, -8)]:
        tables[7].append((2, y, z, len(tables[7])))
    raw = bytearray(halo_collision.HEADER.pack(b'CBSP', 1, *map(len, tables)))
    for fmt, rows in zip(halo_collision.TABLES.values(), tables, strict=True):
        for row in rows:
            raw.extend(struct.pack(fmt, *row))
    halo_collision.read(raw)
    return raw


class MotionTest(unittest.TestCase):
    def test_encounter(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / 'encounter'
            flags = ['-fsanitize=address,undefined'] if os.environ.get('SANITIZE') else []
            subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                            *flags, '-Iengine', 'tools/tests/encounter.c', 'games/halo/main/preview/encounter.c',
                            'engine/physics/bsp_query.c', '-lm', '-o', binary], cwd=ROOT, check=True)
            subprocess.run([binary], input=ramp(0), check=True, timeout=15)

    def test_queries_and_controller(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / 'motion'
            flags = ['-fsanitize=address,undefined'] if os.environ.get('SANITIZE') else []
            subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                            *flags, '-Iengine', 'tools/tests/bsp_motion.c', 'engine/physics/bsp_query.c',
                            'engine/physics/walker.c', '-lm', '-o', binary], cwd=ROOT, check=True)
            subprocess.run([binary], input=ramp(0)+ramp(.25)+ramp(2), check=True, timeout=15)


if __name__ == '__main__':
    unittest.main()
