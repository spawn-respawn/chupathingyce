"""Differential checks for Blood Halo triangle strip iterator C ABI."""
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
class BloodTriangleStripsTest(unittest.TestCase):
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

    def test_triangle_strips_match_c_reference(self):
        reference = self.root / 'triangle_strips.o'
        subprocess.run([
            self.cc, '-std=gnu89', '-O2', '-fshort-wchar', '-fms-extensions',
            '-fcommon', '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT', '-D_ANSI_SOURCE',
            '-D__STRICT_ANSI__', '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'games/halo', '-I', 'games/halo/render',
            '-c', 'games/halo/render/triangle_strips.c', '-o', str(reference),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'triangle-strips-differential'
        subprocess.run([
            self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
            'tools/tests/blood/triangle_strips_differential.c',
            str(reference), str(self.archive), '-Wl,-dead_strip', '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)


if __name__ == '__main__':
    unittest.main()
