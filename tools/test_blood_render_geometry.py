"""Compare the native C and Blood render geometry policies on the same inputs."""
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
class BloodRenderGeometryTest(unittest.TestCase):
    def test_render_geometry_matches_c_reference(self):
        cc = shutil.which('clang') or shutil.which('cc')
        if not cc:
            self.skipTest('requires a C compiler')
        with tempfile.TemporaryDirectory() as tmp:
            archive = Path(tmp) / 'libchupa_render_blood.a'
            subprocess.run([
                'blood', 'build', 'chupa.render', '--emit', 'staticlib', '--release',
                '--target=arm64-apple-macos15.0', '--rt-prefix=chupa_render',
                '-o', str(archive),
            ], cwd=ROOT, check=True, timeout=120)

            def run_probe(name, *flags):
                binary = Path(tmp) / name
                # Compile the inline view helpers and frustum.c in the same mode.
                subprocess.run([
                    cc, '-std=c11', '-O2', '-ffp-contract=off', '-Wall', '-Wextra',
                    '-Werror', '-Iengine', 'tools/tests/blood/render_geometry_differential.c',
                    'engine/render/frustum.c', *flags, '-lm', '-o', str(binary),
                ], cwd=ROOT, check=True, timeout=60)
                return subprocess.check_output([binary], cwd=ROOT, text=True, timeout=30).splitlines()

            reference = run_probe('reference')
            blood = run_probe('blood', '-DCHUPA_BLOOD_RENDER=1', str(archive), '-Wl,-dead_strip')
            self.assertTrue(reference)
            for expected, actual in zip(reference, blood, strict=True):
                with self.subTest(case=expected.split()[0]):
                    self.assertEqual(expected, actual)


if __name__ == '__main__':
    unittest.main()
