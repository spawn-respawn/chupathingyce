"""Differential checks for the Blood-backed camera/following_camera.c adapter."""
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
class BloodFollowingCameraTest(unittest.TestCase):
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
        ], cwd=ROOT, check=True, timeout=240)

    def test_following_camera_adapter_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'source/math', '-I', 'games/halo', '-I', 'games/halo_blood',
            '-I', 'games/halo/camera', '-I', 'games/halo/tags',
            '-I', 'games/halo/gameplay/objects', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/gameplay/units', '-I', 'games/halo/physics',
            '-I', 'games/halo/maps/scenario', '-I', 'games/halo/campaign',
            '-I', 'engine',
        ]
        reference = self.root / 'following_camera_ref.o'
        subprocess.run([
            self.cc, *common,
            '-Dfollowing_camera_new=ref_following_camera_new',
            '-Dfollowing_camera_update=ref_following_camera_update',
            '-Dfollowing_camera_deterministic='
            'ref_following_camera_deterministic',
            '-c', 'games/halo/camera/following_camera.c',
            '-o', str(reference),
        ], cwd=ROOT, check=True, timeout=60)
        adapter = self.root / 'following_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-c',
            'games/halo_blood/adapters/camera/following_camera.c',
            '-o', str(adapter),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'following-camera-adapter-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/following_camera_differential.c',
            str(reference), str(adapter), str(self.archive),
            '-Wl,-dead_strip', '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        result = subprocess.run(
            [str(binary)], cwd=ROOT, check=True,
            capture_output=True, text=True, timeout=120)
        self.assertIn('following_camera differential ok', result.stdout)


if __name__ == '__main__':
    unittest.main()
