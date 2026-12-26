"""Differential checks for Blood game-engine policy helpers."""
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
class BloodGameEngineTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('clang') or shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('clang required')
        cls.cc = cc
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        cls.archive = cls.root / 'libchupa_game_engine_blood.a'
        subprocess.run([
            'blood', 'build', 'chupa.game_engine', '--emit', 'staticlib', '--release',
            '--target=arm64-apple-macos15.0', '--rt-prefix=chupa_game_engine',
            '-o', str(cls.archive),
        ], cwd=ROOT, check=True, timeout=120)

    def test_policy_helpers_match_expected_contracts(self):
        binary = self.root / 'game-engine-policy'
        subprocess.run([
            self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I.',
            'tools/tests/blood/game_engine_policy.c', str(self.archive), '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=30)


if __name__ == '__main__':
    unittest.main()
