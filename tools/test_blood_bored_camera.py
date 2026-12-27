"""Differential checks for the Blood-backed camera/bored_camera.c adapter."""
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
class BloodBoredCameraTest(unittest.TestCase):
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

    def test_bored_camera_matches_c_reference(self):
        # -ffp-contract=off matches the game build and keeps eager random-range
        # multiply-adds from rounding differently than Blood's float arithmetic.
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-DNOD3D', '-DNODSOUND',
            '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'port/include/xdk',
            '-I', 'source', '-I', 'source/cseries', '-I', 'source/math',
            '-I', 'source/units',
            '-I', 'games/halo', '-I', 'games/halo/blood',
            '-I', 'games/halo/tags', '-I', 'games/halo/camera',
            '-I', 'games/halo/gameplay', '-I', 'games/halo/gameplay/objects',
            '-I', 'games/halo/gameplay/units', '-I', 'games/halo/campaign',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        ref_defs = [
            '-Dbored_camera_new=ref_bored_camera_new',
            '-Dbored_camera_update=ref_bored_camera_update',
            '-Dis_bored=ref_is_bored',
            '-Dis_still_bored=ref_is_still_bored',
        ]
        ref_obj = self.root / 'bored_camera_ref.o'
        subprocess.run([
            self.cc, *common, *ref_defs, '-c',
            'games/halo/camera/bored_camera.c', '-o', str(ref_obj),
        ], cwd=ROOT, check=True, timeout=60)
        adapter_obj = self.root / 'bored_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-DCHUPA_BLOOD_HALO_CAMERA_BORED=1', '-c',
            'games/halo/camera/bored_camera.c', '-o', str(adapter_obj),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'bored-camera-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/bored_camera_differential.c',
            str(ref_obj), str(adapter_obj), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        result = subprocess.run([str(binary)], cwd=ROOT,
                                capture_output=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertIn(b'bored_camera differential ok', result.stdout)


if __name__ == '__main__':
    unittest.main()
