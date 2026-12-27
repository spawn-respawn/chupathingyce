"""Differential checks for the Blood-backed camera/orbiting_camera.c adapter."""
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
class BloodOrbitingCameraTest(unittest.TestCase):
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

    def test_orbiting_camera_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source',
            '-I', 'source/cseries', '-I', 'source/math',
            '-I', 'games/halo', '-I', 'games/halo/blood',
            '-I', 'games/halo/camera', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/gameplay/objects',
            '-I', 'games/halo/gameplay/units', '-I', 'games/halo/tags',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        ref_obj = self.root / 'orbiting_camera_ref.o'
        ref_defs = [
            '-Dorbiting_camera_new=ref_orbiting_camera_new',
            '-Dorbiting_camera_update=ref_orbiting_camera_update',
            '-Dplayer_control_get_unit_camera_info='
            'ref_player_control_get_unit_camera_info',
            '-Dobject_get_velocities=ref_object_get_velocities',
            '-Ddirector_inhibit_input=ref_director_inhibit_input',
            '-Deuler_angles2d_from_vector3d='
            'ref_euler_angles2d_from_vector3d',
            '-Dvector3d_from_euler_angles2d='
            'ref_vector3d_from_euler_angles2d',
            '-Dobserver_up_from_forward=ref_observer_up_from_forward',
        ]
        subprocess.run([
            self.cc, *common, *ref_defs, '-c',
            'games/halo/camera/orbiting_camera.c', '-o', str(ref_obj),
        ], cwd=ROOT, check=True, timeout=60)
        adapter_obj = self.root / 'orbiting_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-DCHUPA_BLOOD_HALO_CAMERA_ORBITING=1', '-c',
            'games/halo/camera/orbiting_camera.c', '-o', str(adapter_obj),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'orbiting-camera-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/orbiting_camera_differential.c',
            str(ref_obj), str(adapter_obj), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        result = subprocess.run([str(binary)], cwd=ROOT, check=True,
                                capture_output=True, text=True, timeout=60)
        self.assertIn('orbiting_camera differential ok', result.stdout)


if __name__ == '__main__':
    unittest.main()
