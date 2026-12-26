"""Inline-helper routes through the Blood archive."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/source/libchupa_engine.a'


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodInlineTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)

    def test_inline_headers_route_through_blood(self):
        cases = (
            ('foundation', 'tools/tests/engine_foundation_test.c',
             ['-DCHUPA_BLOOD_MEMORY=1', '-DCHUPA_BLOOD_PHYSICS=1']),
            ('math-audio-bsp', 'tools/tests/engine_serialization_math_test.c',
             ['-DCHUPA_BLOOD_AUDIO=1', '-DCHUPA_BLOOD_PHYSICS=1', '-DCHUPA_BLOOD_MATH=1']),
            ('geometry', 'tools/tests/engine_view_geometry_test.c',
             ['-DCHUPA_BLOOD_RENDER=1', '-DCHUPA_BLOOD_MATH=1']),
        )
        for name, source, flags in cases:
            binary = self.root / name
            subprocess.run([self.cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                            '-Isource', *flags, source, str(ARCHIVE), '-lm', '-o', str(binary)],
                           cwd=ROOT, check=True, timeout=120)
            subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=30)


if __name__ == '__main__':
    unittest.main()
