"""Differential checks for the Blood-backed camera/editor_flying_camera.c adapter."""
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
class BloodEditorFlyingCameraTest(unittest.TestCase):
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

    def test_editor_flying_camera_adapter_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'source/math', '-I', 'games/halo', '-I', 'games/halo/camera',
            '-I', 'games/halo_blood', '-I', 'games/halo/tags',
            '-I', 'games/halo/gameplay/objects', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        reference = self.root / 'editor_flying_camera_ref.o'
        reference_defines = [
            '-Deditor_camera_new=ref_editor_camera_new',
            '-Deditor_camera_update=ref_editor_camera_update',
            '-Deditor_camera_get_focus=ref_editor_camera_get_focus',
            '-Deditor_camera_set_focus=ref_editor_camera_set_focus',
            '-Deditor_camera_set_position=ref_editor_camera_set_position',
            '-Deditor_camera_move_to_point=ref_editor_camera_move_to_point',
            '-Deditor_camera_set_position_and_roll='
            'ref_editor_camera_set_position_and_roll',
            '-Deditor_camera_set_unit_focus=ref_editor_camera_set_unit_focus',
            '-Deditor_camera_bump_speed=ref_editor_camera_bump_speed',
            '-Deditor_camera_use_roll=ref_editor_camera_use_roll',
            '-Deditor_camera_set_mode=ref_editor_camera_set_mode',
            '-Deditor_camera_get_speed=ref_editor_camera_get_speed',
            '-Deditor_camera_get_unit_focus=ref_editor_camera_get_unit_focus',
            '-Deditor_camera_get_mode=ref_editor_camera_get_mode',
            '-Deditor_camera_get_scripted=ref_editor_camera_get_scripted',
            '-Deditor_camera_set_scripted=ref_editor_camera_set_scripted',
            '-Deditor_camera_get_field_of_view='
            'ref_editor_camera_get_field_of_view',
            '-Deditor_custom_render=ref_editor_custom_render',
        ]
        subprocess.run([
            self.cc, *common, *reference_defines, '-c',
            'games/halo/camera/editor_flying_camera.c', '-o', str(reference),
        ], cwd=ROOT, check=True, timeout=60)
        adapter = self.root / 'editor_flying_camera_adapter.o'
        subprocess.run([
            self.cc, *common, '-c',
            'games/halo_blood/adapters/camera/editor_flying_camera.c',
            '-o', str(adapter),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'editor-flying-camera-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/editor_flying_camera_differential.c',
            str(reference), str(adapter), str(self.archive),
            '-Wl,-dead_strip', '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        result = subprocess.run([str(binary)], cwd=ROOT, check=True,
                                capture_output=True, text=True, timeout=120)
        self.assertIn('editor_flying_camera differential ok', result.stdout)


if __name__ == '__main__':
    unittest.main()
