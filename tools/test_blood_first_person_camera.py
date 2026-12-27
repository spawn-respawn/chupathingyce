"""Differential checks for the Blood-backed camera/first_person_camera.c adapter."""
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
class BloodFirstPersonCameraTest(unittest.TestCase):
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

    def test_first_person_camera_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DNOD3D', '-DNODSOUND', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'port/include/xdk',
            '-I', 'source', '-I', 'source/cseries', '-I', 'source/math',
            '-I', 'source/units', '-I', 'games/halo',
            '-I', 'games/halo_blood', '-I', 'games/halo/tags',
            '-I', 'games/halo/camera', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/gameplay/objects',
            '-I', 'games/halo/gameplay/units', '-I', 'games/halo/campaign',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        reference = self.root / 'first_person_camera_ref.o'
        subprocess.run([
            self.cc, *common,
            '-Dfirst_person_camera_new=ref_first_person_camera_new',
            '-Dfirst_person_camera_deterministic='
            'ref_first_person_camera_deterministic',
            '-Dfirst_person_camera_fake=ref_first_person_camera_fake',
            '-Dfirst_person_camera_update=ref_first_person_camera_update',
            '-c', 'games/halo/camera/first_person_camera.c',
            '-o', str(reference),
        ], cwd=ROOT, check=True, timeout=60)
        adapter = self.root / 'first_person_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-c',
            'games/halo_blood/adapters/camera/first_person_camera.c',
            '-o', str(adapter),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'first-person-camera-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/first_person_camera_differential.c',
            str(reference), str(adapter), str(self.archive),
            '-Wl,-dead_strip', '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        result = subprocess.run([str(binary)], cwd=ROOT, check=True,
                                capture_output=True, text=True, timeout=120)
        self.assertIn('first_person_camera differential ok', result.stdout)


if __name__ == '__main__':
    unittest.main()
