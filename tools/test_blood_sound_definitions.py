"""Differential checks for the Blood-backed sound/sound_definitions.c adapter."""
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
class BloodSoundDefinitionsTest(unittest.TestCase):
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

    def test_sound_definitions_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions',
            '-fcommon', '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT',
            '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries', '-I', 'source/math',
            '-I', 'games/halo', '-I', 'games/halo/blood', '-I', 'games/halo/sound',
            '-I', 'games/halo/tags', '-I', 'games/halo/gameplay/objects',
            '-I', 'games/halo/gameplay', '-I', 'games/halo/physics',
            '-I', 'games/halo/maps/scenario', '-I', 'engine',
        ]
        ref_obj = self.root / 'sound_definitions_ref.o'
        ref_defs = [
            '-Dsound_definition_get_maximum_distance=ref_sound_definition_get_maximum_distance',
            '-Dsound_definition_get_minimum_distance=ref_sound_definition_get_minimum_distance',
            '-Dsound_permutation_get_mouth_aperture=ref_sound_permutation_get_mouth_aperture',
            '-Dsound_definition_find_pitch_range_by_pitch=ref_sound_definition_find_pitch_range_by_pitch',
            '-Dtry_to_reset_permutations=ref_try_to_reset_permutations',
            '-Dsound_permutation_get_real_mouth_aperture=ref_sound_permutation_get_real_mouth_aperture',
            '-Dsound_definition_next_permutation=ref_sound_definition_next_permutation',
            '-Dsound_sample_rate_samples_per_second=ref_sound_sample_rate_samples_per_second',
            '-Doo_unsigned_char_max=ref_oo_unsigned_char_max',
        ]
        subprocess.run([
            self.cc, *common, *ref_defs, '-c',
            'games/halo/sound/sound_definitions.c', '-o', str(ref_obj),
        ], cwd=ROOT, check=True, timeout=60)
        adapter_obj = self.root / 'sound_definitions_adapter.o'
        subprocess.run([
            self.cc, *common,
            '-DCHUPA_BLOOD_HALO_SOUND_DEFINITIONS=1', '-c',
            'games/halo/sound/sound_definitions.c', '-o', str(adapter_obj),
        ], cwd=ROOT, check=True, timeout=60)
        binary = self.root / 'sound-definitions-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/sound_definitions_differential.c',
            str(ref_obj), str(adapter_obj), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=120)


if __name__ == '__main__':
    unittest.main()
