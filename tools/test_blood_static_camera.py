"""Differential checks for the Blood-backed camera/static_camera.c adapter."""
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
class BloodStaticCameraTest(unittest.TestCase):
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

    def test_static_camera_adapter_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions',
            '-fcommon', '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT',
            '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'source/math', '-I', 'games/halo', '-I', 'games/halo/camera',
            '-I', 'games/halo/blood', '-I', 'games/halo/tags',
            '-I', 'games/halo/gameplay/objects', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        reference = self.root / 'static_camera_ref.o'
        subprocess.run([
            self.cc, *common,
            '-Dstatic_camera_new=ref_static_camera_new',
            '-Dstatic_camera_update=ref_static_camera_update',
            '-c', 'games/halo/camera/static_camera.c', '-o', str(reference),
        ], cwd=ROOT, check=True, timeout=60)
        adapter = self.root / 'static_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-DCHUPA_BLOOD_HALO_CAMERA_STATIC=1', '-c',
            'games/halo/camera/static_camera.c', '-o', str(adapter),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'static-camera-adapter-differential'
        subprocess.run([
            self.cc, *common,
            '-DSTATIC_CAMERA_ADAPTER_DIFFERENTIAL=1',
            'tools/tests/blood/static_camera_differential.c',
            str(reference), str(adapter), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)


if __name__ == '__main__':
    unittest.main()
