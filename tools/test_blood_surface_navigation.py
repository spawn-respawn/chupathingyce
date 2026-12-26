"""Run the surface navigation and job scheduler C fixtures through Blood."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_engine.a'


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodSurfaceNavigationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        cls.tmp = tempfile.TemporaryDirectory(prefix='surface-blood-')
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        symbols = subprocess.check_output(['nm', '-gU', str(ARCHIVE)])
        if b'chupa_blood_surface_jobs_step' not in symbols:
            raise unittest.SkipTest('engine archive lacks Blood surface navigation')

    def build_run(self, name, sources):
        binary = self.root / name
        subprocess.run([self.cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
            '-Iengine', '-DCHUPA_BLOOD_NAVIGATION=1',
            *map(str, sources), str(ARCHIVE), '-lm', '-o', str(binary)],
            cwd=ROOT, check=True, timeout=120)
        result = subprocess.run([str(binary)], cwd=ROOT, capture_output=True, text=True,
                                timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_surface_navigation_and_jobs_through_blood(self):
        self.build_run('surface', ['tools/test_surface_navigation.c',
            'engine/navigation/surface_navigation.c'])
        self.build_run('surface-jobs', ['tools/test_surface_navigation_jobs.c',
            'engine/navigation/surface_navigation.c',
            'engine/navigation/surface_navigation_jobs.c'])


if __name__ == '__main__':
    unittest.main()
