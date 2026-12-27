"""Differential checks for the Blood-backed effects/contrails.c adapter."""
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
class BloodContrailsTest(unittest.TestCase):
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

    def test_contrails_matches_c_reference(self):
        common = [
            '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions',
            '-fcommon', '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT',
            '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-Wno-everything',
            '-include', 'port/linux/include/halo_linux_prefix.h',
            '-I', 'port/linux/include', '-I', 'source', '-I', 'source/cseries',
            '-I', 'source/math', '-I', 'games/halo', '-I', 'games/halo/blood',
            '-I', 'games/halo/tags', '-I', 'games/halo/gameplay/objects',
            '-I', 'games/halo/gameplay', '-I', 'games/halo/physics',
            '-I', 'games/halo/maps/scenario', '-I', 'engine',
        ]
        ref_obj = self.root / 'contrails_ref.o'
        ref_defs = [
            '-Dcontrail_scale_value=ref_contrail_scale_value',
            '-Dcontrail_scale_random_value=ref_contrail_scale_random_value',
            '-Dcontrails_initialize=ref_contrails_initialize',
            '-Dcontrails_initialize_for_new_map=ref_contrails_initialize_for_new_map',
            '-Dcontrails_dispose_from_old_map=ref_contrails_dispose_from_old_map',
            '-Dcontrails_dispose=ref_contrails_dispose',
            '-Dcontrails_disconnect_from_structure_bsp=ref_contrails_disconnect_from_structure_bsp',
            '-Dcontrails_reconnect_to_structure_bsp=ref_contrails_reconnect_to_structure_bsp',
            '-Dcontrail_delete=ref_contrail_delete',
            '-Dcontrail_new=ref_contrail_new',
            '-Dcontrail_owner_collision=ref_contrail_owner_collision',
            '-Dcontrails_update=ref_contrails_update',
            '-Dcontrail_data=ref_contrail_data',
            '-Dcontrail_point_data=ref_contrail_point_data',
        ]
        subprocess.run([
            self.cc, *common, *ref_defs, '-c',
            'games/halo/effects/contrails.c', '-o', str(ref_obj),
        ], cwd=ROOT, check=True, timeout=120)
        adapter_obj = self.root / 'contrails_adapter.o'
        subprocess.run([
            self.cc, *common, '-DCHUPA_BLOOD_HALO_EFFECTS_CONTRAILS=1', '-c',
            'games/halo/effects/contrails.c', '-o', str(adapter_obj),
        ], cwd=ROOT, check=True, timeout=120)
        binary = self.root / 'contrails-differential'
        subprocess.run([
            self.cc, *common,
            'tools/tests/blood/contrails_differential.c',
            str(ref_obj), str(adapter_obj), str(self.archive),
            '-lm', '-o', str(binary),
        ], cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=120)


if __name__ == '__main__':
    unittest.main()
