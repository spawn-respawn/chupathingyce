"""Differential checks for Blood CBSP, ground, walker and fixed-step adapters."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_engine.a'
sys.path.insert(0, str(ROOT / 'tools'))
import test_bsp_motion  # noqa: E402


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodPhysicsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        if b'chupa_blood_physics_bsp_sweep' not in subprocess.check_output(
                ['nm', '-gU', str(ARCHIVE)]):
            raise unittest.SkipTest('engine archive was built without Blood')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        cls.binary = cls.root / 'physics-differential'
        flags = [cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Iengine']
        def reference(source, name, aliases):
            out = cls.root / (name + '-reference.o')
            subprocess.run([*flags, *aliases, '-c', source, '-o', str(out)],
                           cwd=ROOT, check=True, timeout=60)
            return out
        refs = [
            reference('engine/physics/bsp_query.c', 'bsp', [
                '-Dbsp_table_stride=ref_bsp_table_stride',
                '-Dbsp_tables_valid=ref_bsp_tables_valid',
                '-Dbsp_open=ref_bsp_open', '-Dbsp_sweep=ref_bsp_sweep',
                '-Dbsp_raycast=ref_bsp_raycast']),
            reference('engine/physics/ground.c', 'ground',
                      ['-Dground_query=ref_ground_query']),
            reference('engine/physics/walker.c', 'walker',
                      ['-Dwalker_step=ref_walker_step']),
            reference('engine/core/fixed_step.c', 'fixed-step',
                      ['-Dchupa_fixed_step_ticks=ref_chupa_fixed_step_ticks']),
        ]
        subprocess.run([*flags, 'tools/tests/blood/physics_differential.c',
                        *map(str, refs), str(ARCHIVE), '-lm', '-o', str(cls.binary)],
                       cwd=ROOT, check=True, timeout=120)

    def fixtures(self):
        return b''.join(bytes(test_bsp_motion.ramp(slope)) for slope in (0, .25, 2))

    def test_reference_and_blood_match(self):
        result = subprocess.run([str(self.binary)], input=self.fixtures(),
                                capture_output=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertIn(b'physics differential', result.stdout)

    def test_existing_motion_and_encounter_suites_through_blood(self):
        cc = self.cc
        flags = [cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                 '-DCHUPA_BLOOD_PHYSICS', '-Iengine']
        motion = self.root / 'motion'
        subprocess.run([*flags, 'tools/tests/bsp_motion.c', 'engine/physics/bsp_query.c',
                        'engine/physics/walker.c', str(ARCHIVE), '-lm', '-o', str(motion)],
                       cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(motion)], input=self.fixtures(), check=True, timeout=30)
        encounter = self.root / 'encounter'
        subprocess.run([*flags, 'tools/tests/encounter.c',
                        'games/halo/main/preview/encounter.c',
                        'engine/physics/bsp_query.c', str(ARCHIVE), '-lm',
                        '-o', str(encounter)], cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(encounter)], input=bytes(test_bsp_motion.ramp(0)),
                       check=True, timeout=30)

    def test_fallback_build_remains_independent(self):
        cc = self.cc
        binary = self.root / 'motion-fallback'
        subprocess.run([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Iengine',
                        'tools/tests/bsp_motion.c', 'engine/physics/bsp_query.c',
                        'engine/physics/walker.c', '-lm', '-o', str(binary)],
                       cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], input=self.fixtures(), check=True, timeout=30)


if __name__ == '__main__':
    unittest.main()
