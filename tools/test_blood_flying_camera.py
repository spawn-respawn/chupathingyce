"""Differential checks for the Blood-backed camera/flying_camera.c adapter."""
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
class BloodFlyingCameraTest(unittest.TestCase):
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
        ], cwd=ROOT, check=True, timeout=180)

    def test_flying_camera_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT',
            '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'source/math', '-I', 'games/halo', '-I', 'games/halo/blood',
            '-I', 'games/halo/camera', '-I', 'games/halo/tags',
            '-I', 'games/halo/gameplay/objects', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        ref_obj = self.root / 'flying_camera_ref.o'
        ref_defs = [
            '-Dflying_camera_new=ref_flying_camera_new',
            '-Dflying_camera_new_from_point_and_vector='
            'ref_flying_camera_new_from_point_and_vector',
            '-Dflying_camera_update=ref_flying_camera_update',
        ]
        subprocess.run([
            self.cc, *common, *ref_defs, '-c',
            'games/halo/camera/flying_camera.c', '-o', str(ref_obj),
        ], cwd=ROOT, check=True, timeout=60)
        adapter_obj = self.root / 'flying_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-DCHUPA_BLOOD_HALO_CAMERA_FLYING=1', '-c',
            'games/halo/camera/flying_camera.c', '-o', str(adapter_obj),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'flying-camera-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/flying_camera_differential.c',
            str(ref_obj), str(adapter_obj), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)


if __name__ == '__main__':
    unittest.main()
