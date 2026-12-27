"""Differential checks for the Blood-backed sound/ima_adpcm.c adapter."""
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
class BloodImaAdpcmTest(unittest.TestCase):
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

    def _compile(self, common, source, extra, obj_name):
        obj = self.root / obj_name
        subprocess.run([
            self.cc, *common, *extra, '-c', source, '-o', str(obj),
        ], cwd=ROOT, check=True, timeout=120)
        return str(obj)

    def test_ima_adpcm_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions',
            '-fcommon', '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT',
            '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source',
            '-I', 'source/cseries', '-I', 'source/math',
            '-I', 'games/halo', '-I', 'games/halo/blood',
            '-I', 'games/halo/sound', '-I', 'games/halo/tags',
            '-I', 'games/halo/effects', '-I', 'games/halo/gameplay',
            '-I', 'games/halo/gameplay/objects', '-I', 'games/halo/physics',
            '-I', 'games/halo/maps/scenario', '-I', 'engine',
        ]
        ref_ima = self._compile(
            common, 'games/halo/sound/ima_adpcm.c',
            [
                '-Dcompress_ima_adpcm_audio_data='
                'ref_compress_ima_adpcm_audio_data',
                '-Ddecompress_ima_adpcm_audio_data='
                'ref_decompress_ima_adpcm_audio_data',
                '-Dbyte_swap_bungie_ima_adpcm_header='
                'ref_byte_swap_bungie_ima_adpcm_header',
            ], 'ima_adpcm_ref.o')
        ref_engine = self._compile(
            common, 'engine/audio/ima_adpcm.c', [],
            'engine_audio_ima_adpcm_ref.o')
        ref_swap = self._compile(
            common, 'source/memory/byte_swapping.c', [],
            'byte_swapping_ref.o')
        adapter = self._compile(
            common, 'games/halo/sound/ima_adpcm.c',
            ['-DCHUPA_BLOOD_HALO_SOUND_IMA_ADPCM=1'],
            'ima_adpcm_adapter.o')
        binary = self.root / 'ima-adpcm-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/ima_adpcm_differential.c',
            ref_ima, ref_engine, ref_swap, adapter, str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=120)


if __name__ == '__main__':
    unittest.main()
