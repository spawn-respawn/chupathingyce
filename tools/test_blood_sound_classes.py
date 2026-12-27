"""Differential checks for the Blood-backed sound/sound_classes.c adapter."""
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
class BloodSoundClassesTest(unittest.TestCase):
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

    def test_sound_classes_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-ffp-contract=off', '-fshort-wchar',
            '-fms-extensions', '-fcommon', '-D_FORTIFY_SOURCE=0',
            '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include',
            '-I', 'source', '-I', 'source/cseries', '-I', 'source/math',
            '-I', 'source/saved games', '-I', 'source/memory',
            '-I', 'source/structures', '-I', 'source/tags',
            '-I', 'source/tag_files', '-I', 'source/objects',
            '-I', 'games/halo', '-I', 'games/halo/blood',
            '-I', 'games/halo/sound', '-I', 'games/halo/tags',
            '-I', 'games/halo/gameplay/objects', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/physics', '-I', 'games/halo/maps/scenario',
            '-I', 'engine',
        ]
        ref_obj = self.root / 'sound_classes_ref.o'
        ref_defs = [
            '-Dsound_class_get=ref_sound_class_get',
            '-Dsound_classes_initialize=ref_sound_classes_initialize',
            '-Dsound_classes_initialize_for_new_map=ref_sound_classes_initialize_for_new_map',
            '-Dsound_class_get_gain=ref_sound_class_get_gain',
            '-Ddebug_sound_classes_enable=ref_debug_sound_classes_enable',
            '-Ddebug_sound_classes_set_distances=ref_debug_sound_classes_set_distances',
            '-Dsound_class_set_gain=ref_sound_class_set_gain',
            '-Dsound_classes_dispose_from_old_map=ref_sound_classes_dispose_from_old_map',
            '-Dsound_classes_dispose=ref_sound_classes_dispose',
            '-Dsound_classes_update=ref_sound_classes_update',
            '-Ddebug_sound_classes_set_wet=ref_debug_sound_classes_set_wet',
            '-Dsound_class_data=ref_sound_class_data',
            '-Dsound_classes=ref_sound_classes',
            '-Dsound_class_names=ref_sound_class_names',
        ]
        subprocess.run([
            self.cc, *common, *ref_defs, '-c',
            'games/halo/sound/sound_classes.c', '-o', str(ref_obj),
        ], cwd=ROOT, check=True, timeout=60)
        adapter_obj = self.root / 'sound_classes_adapter.o'
        subprocess.run([
            self.cc, *common, '-DCHUPA_BLOOD_HALO_SOUND_CLASSES=1', '-c',
            'games/halo/sound/sound_classes.c', '-o', str(adapter_obj),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'sound-classes-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/sound_classes_differential.c',
            str(ref_obj), str(adapter_obj), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)


if __name__ == '__main__':
    unittest.main()
