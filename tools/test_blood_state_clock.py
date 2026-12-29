"""Differential checks for Blood Halo simulation clock C ABI."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood staticlib targets native macOS arm64')
@unittest.skipUnless(shutil.which('blood'), 'blood compiler not installed')
class BloodStateClockTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('clang') or shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('clang required')
        cls.cc = cc
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        cls.archive = cls.root / 'libchupa_halo_blood.a'
        subprocess.run([
            'blood', 'build', 'chupa.halo', '--emit', 'staticlib', '--release',
            '--target=arm64-apple-macos15.0', '--rt-prefix=chupa_halo',
            '-o', str(cls.archive),
        ], cwd=ROOT, check=True, timeout=120)

    def test_state_clock_matches_c_reference(self):
        binary = self.root / 'state-clock-differential'
        subprocess.run([
            self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
            'tools/tests/blood/state_clock_differential.c',
            'source/game/state/simulation_clock.c',
            'engine/memory/arena.c',
            'engine/serialization/crc32.c',
            str(self.archive), '-Wl,-dead_strip', '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)


if __name__ == '__main__':
    unittest.main()
