"""Standalone Blood game-loop parity and Metal preview smoke checks."""
import os
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_engine.a'
PREVIEW = ROOT / 'build/chupa-preview'
sys.path.insert(0, str(ROOT / 'tools'))
import test_bsp_motion  # noqa: E402


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodGameLoopTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        if b'chupa_blood_sim_tick' not in subprocess.check_output(
                ['nm', '-gU', str(ARCHIVE)]):
            raise unittest.SkipTest('engine archive was built without Blood simulation')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        cls.binary = cls.root / 'simulation-differential'
        flags = [cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Iengine']
        def reference(source, name, aliases):
            out = cls.root / (name + '-reference.o')
            subprocess.run([*flags, *aliases, '-c', source, '-o', str(out)],
                           cwd=ROOT, check=True, timeout=60)
            return out
        bsp_aliases = [
            '-Dbsp_table_stride=ref_bsp_table_stride',
            '-Dbsp_tables_valid=ref_bsp_tables_valid',
            '-Dbsp_open=ref_bsp_open', '-Dbsp_sweep=ref_bsp_sweep',
            '-Dbsp_raycast=ref_bsp_raycast']
        refs = [
            reference('engine/physics/bsp_query.c', 'bsp', bsp_aliases),
            reference('engine/physics/walker.c', 'walker',
                      ['-Dwalker_step=ref_walker_step']),
            reference('games/halo/main/preview/encounter.c', 'encounter', [
                *bsp_aliases,
                '-Dencounter_step=ref_encounter_step',
                '-Dencounter_blocks=ref_encounter_blocks',
                '-Dencounter_pose=ref_encounter_pose']),
        ]
        subprocess.run([*flags, 'tools/tests/blood/simulation_differential.c',
                        *map(str, refs), str(ARCHIVE), '-lm', '-o', str(cls.binary)],
                       cwd=ROOT, check=True, timeout=120)

    def fixtures(self):
        return b''.join(bytes(test_bsp_motion.ramp(slope)) for slope in (0, .25, 2))

    def test_simulation_differential(self):
        result = subprocess.run([str(self.binary)], input=self.fixtures(),
                                capture_output=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertIn(b'simulation differential', result.stdout)

    def test_encounter_adapter_through_blood(self):
        binary = self.root / 'encounter'
        subprocess.run([self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-DCHUPA_BLOOD_PHYSICS', '-DCHUPA_BLOOD_SIMULATION',
                        '-Iengine', 'tools/tests/encounter.c',
                        'games/halo/main/preview/encounter.c',
                        'engine/physics/bsp_query.c', str(ARCHIVE), '-lm',
                        '-o', str(binary)], cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], input=bytes(test_bsp_motion.ramp(0)),
                       check=True, timeout=30)

    def test_encounter_load_blood_and_c_fallback(self):
        def build(name, *flags):
            binary = self.root / name
            subprocess.run([self.cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', *flags,
                            '-Iengine', 'tools/tests/blood/encounter_load_test.c',
                            'games/halo/main/preview/encounter.c', *([] if 'fallback' in name else [str(ARCHIVE)]),
                            *(['engine/physics/bsp_query.c'] if 'fallback' in name else []),
                            '-lm', '-o', str(binary)], cwd=ROOT, check=True, timeout=120)
            subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=30)
        build('encounter-load-blood', '-DCHUPA_BLOOD_PHYSICS=1', '-DCHUPA_BLOOD_SIMULATION=1')
        build('encounter-load-fallback')

    def test_preview_metal_smoke_with_local_package(self):
        package = ROOT / 'build/bg-demo/standalone'
        catalog = package / 'catalog.json'
        if not PREVIEW.is_file() or not catalog.is_file():
            self.skipTest('missing build/chupa-preview or local converted package')
        capture = self.root / 'loop.bmp'
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO_', 'CHUPA_'))}
        env['CHUPA_CAPTURE'] = str(capture)
        result = subprocess.run([str(PREVIEW), '--smoke', str(package)],
                                cwd=ROOT, env=env, capture_output=True, text=True,
                                timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout[-1000:] + result.stderr[-1000:])
        self.assertIn('71 scenario starts; #22 at', result.stdout)
        self.assertIn('Picked up assault rifle: 60 rounds', result.stdout)
        self.assertIn('Hit: 10.0 damage, target shield 65.0 health 75.0', result.stdout)
        self.assertIn('world: scenario spawn, walk, pickup, fire and damage passed', result.stdout)
        data = capture.read_bytes()
        self.assertEqual(data[:2], b'BM')
        self.assertGreater(len(data), 1000)
        # BMP header records the host's backing pixel size (960x540 at 1x or 1920x1080 Retina).
        width, height = struct.unpack_from('<ii', data, 18)
        self.assertGreater(width, 0)
        self.assertGreater(abs(height), 0)
        self.assertEqual(width * 9, abs(height) * 16)
        offset = struct.unpack_from('<I', data, 10)[0]
        colors = set()
        for y in range(0, abs(height), max(1, abs(height) // 32)):
            row = offset + y * ((width * 3 + 3) & ~3)
            for x in range(0, width, max(1, width // 32)):
                colors.add(data[row + x * 3:row + x * 3 + 3])
        self.assertGreater(len(colors), 24, 'preview capture is missing scene detail')


if __name__ == '__main__':
    unittest.main()
