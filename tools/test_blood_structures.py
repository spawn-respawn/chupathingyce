"""Differential checks for Blood native BSP mesh conversion."""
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
class BloodStructuresTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('clang') or shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('clang required')
        cls.cc = cc
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        cls.archive = cls.root / 'libchupa_structures_blood.a'
        subprocess.run([
            'blood', 'build', 'chupa.structures', '--emit', 'staticlib', '--release',
            '--target=arm64-apple-macos15.0', '--rt-prefix=chupa_structures',
            '-o', str(cls.archive),
        ], cwd=ROOT, check=True, timeout=120)

    def build_and_run(self, name, sources, flags=()):
        binary = self.root / name
        subprocess.run([self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-Isource', *flags, *sources, '-o', str(binary)],
                       cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)

    def test_c_fallback_fixture(self):
        self.build_and_run('bsp-mesh-c-fallback', [
            'tools/tests/native_bsp_mesh_test.c', 'source/structures/native_bsp_mesh.c',
        ])

    def test_blood_adapter_fixture(self):
        self.build_and_run('bsp-mesh-c-blood', [
            'tools/tests/native_bsp_mesh_test.c', 'source/structures/native_bsp_mesh.c',
        ], ['-DCHUPA_BLOOD_STRUCTURES=1', str(self.archive)])

    def test_blood_matches_c_reference(self):
        reference = self.root / 'bsp_mesh_reference.o'
        subprocess.run([self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-Isource', '-Dhalo_bsp_mesh_compile=ref_halo_bsp_mesh_compile',
                        '-Dhalo_bsp_mesh_gather_indices=ref_halo_bsp_mesh_gather_indices',
                        '-c', 'source/structures/native_bsp_mesh.c', '-o', str(reference)],
                       cwd=ROOT, check=True, timeout=120)
        self.build_and_run('bsp-mesh-differential', [
            'tools/tests/blood/bsp_mesh_differential.c', 'source/structures/native_bsp_mesh.c',
            str(reference), str(self.archive),
        ], ['-DCHUPA_BLOOD_STRUCTURES=1'])


if __name__ == '__main__':
    unittest.main()
