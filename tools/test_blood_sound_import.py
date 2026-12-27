"""Differential checks for Blood Halo sound import C ABI."""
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
class BloodSoundImportTest(unittest.TestCase):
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

    def test_sound_import_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions',
            '-fcommon', '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT',
            '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'games/halo', '-I', 'engine',
        ]
        objects = []
        for source in [
            'games/halo/sound/sound_import/sound_import.c',
            'games/halo/sound/sound_import/sound_wave.c',
            'games/halo/sound/sound_import/sound_aiff.c',
            'source/memory/byte_swapping.c',
        ]:
            obj = self.root / (Path(source).stem + '.o')
            subprocess.run([
                self.cc, *common, '-c', source, '-o', str(obj),
            ], cwd=ROOT, check=True, timeout=60)
            objects.append(str(obj))
        binary = self.root / 'sound-import-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/sound_import_differential.c',
            *objects, str(self.archive), '-Wl,-dead_strip', '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)


if __name__ == '__main__':
    unittest.main()
