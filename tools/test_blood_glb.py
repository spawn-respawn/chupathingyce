"""Differential GLB scene, material, image and motion checks through Blood."""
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
import test_glb_scene  # noqa: E402


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodGlbTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        cls.scene = cls.root / 'glb-test'
        cls.motion = cls.root / 'glb-motion'
        base = [cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                '-DCHUPA_BLOOD_GLB_LOADER=1', '-DCHUPA_BLOOD_ASSETS=1', '-Iengine', '-Iport/third_party/stb', '-I.',
                'engine/platform/glb.c', 'engine/platform/glb_motion.c',
                'engine/assets/asset_source.c']
        for output, test in ((cls.scene, 'glb_test.c'), (cls.motion, 'glb_motion_test.c')):
            subprocess.run([*base, f'tools/tests/{test}', str(ARCHIVE), '-lm', '-o', str(output)],
                           cwd=ROOT, check=True, timeout=120)

    def test_scene_fixtures_through_blood(self):
        path = self.root / 'scene.glb'
        for args in ([], ['mixed'], ['lightmap']):
            test_glb_scene.fixture(path, args[0] if args else None)
            result = subprocess.run([str(self.scene), str(path), *args],
                                    capture_output=True, text=True, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
        for bad in ('index', 'bounds', 'external', 'image', 'cycle', 'missing_uv1',
                    'bad_layer', 'bad_fog', 'bad_motion', 'bad_plane', 'bad_program',
                    'bad_volume', 'bad_glow'):
            test_glb_scene.fixture(path, bad)
            result = subprocess.run([str(self.scene), str(path), 'reject'],
                                    capture_output=True, text=True, timeout=10)
            self.assertEqual(result.returncode, 0, f'{bad}: {result.stderr}')

    def test_motion_fixtures_through_blood(self):
        path = self.root / 'animated.glb'
        test_glb_scene.fixture(path, animated=True)
        result = subprocess.run([str(self.motion), str(path)],
                                capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        for bad in ('joint', 'zero', 'extra', 'times', 'quaternion'):
            test_glb_scene.fixture(path, bad, animated=True)
            result = subprocess.run([str(self.motion), str(path), 'reject'],
                                    capture_output=True, text=True, timeout=10)
            self.assertEqual(result.returncode, 0, f'{bad}: {result.stderr}')


if __name__ == '__main__':
    unittest.main()
