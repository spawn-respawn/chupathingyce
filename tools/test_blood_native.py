"""Build and run the Blood-native world smoke executable without configure.py/Ninja."""
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = ROOT / 'build/bg-demo/standalone'


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood native executable targets macOS arm64')
@unittest.skipUnless(shutil.which('blood'), 'blood compiler not found')
class BloodNativeExecutableTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix='chupa-native-test-')
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.binary = Path(cls.tmp.name) / 'chupa-native'
        subprocess.run(['blood', 'build', 'games/halo/native', '-o', str(cls.binary)],
                       cwd=ROOT, check=True, timeout=240)
        cls.symbols = subprocess.check_output(['nm', '-gU', str(cls.binary)], text=True)

    def test_executable_exports_only_entry_and_required_host_bridge(self):
        names = [line.split()[-1] for line in self.symbols.splitlines() if line.strip()]
        self.assertIn('_main', names)
        self.assertFalse(any('chupa_blood_' in name for name in names),
                         'native executable must not export compatibility FFI wrappers')
        for name in names:
            self.assertTrue(name in ('__mh_execute_header', '_main') or
                            name.startswith('_chupa_host_glb_'), name)

    @unittest.skipUnless(PACKAGE.is_dir(), 'local converted Blood Gulch package missing')
    def test_blood_gulch_headless_smoke_direct_blood(self):
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO_', 'CHUPA_'))}
        result = subprocess.run([str(self.binary), '--smoke', str(PACKAGE)],
                                cwd=ROOT, env=env, capture_output=True, text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('71 scenario starts; #22 at', result.stdout)
        self.assertIn('Picked up assault rifle: 60 rounds', result.stdout)
        self.assertIn('Hit: 10.0 damage, target shield 65.0 health 75.0', result.stdout)
        self.assertIn('world: scenario spawn, walk, pickup, fire and damage passed', result.stdout)


if __name__ == '__main__':
    unittest.main()
