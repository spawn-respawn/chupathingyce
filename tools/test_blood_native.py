"""Build and exercise the Blood-native graphical game without configure.py/Ninja."""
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
        subprocess.run(['blood', 'build', 'port/macos/native', '-o', str(cls.binary)],
                       cwd=ROOT, check=True, timeout=240)
        cls.symbols = subprocess.check_output(['nm', '-gU', str(cls.binary)], text=True)

    def test_executable_exports_only_entry_and_required_host_bridge(self):
        names = [line.split()[-1] for line in self.symbols.splitlines() if line.strip()]
        self.assertIn('_main', names)
        self.assertFalse(any('chupa_blood_' in name for name in names),
                         'native executable must not export compatibility FFI wrappers')
        self.assertEqual(set(names), {'__mh_execute_header', '_main',
                                      '_chupa_host_render_policy'})

    @unittest.skipUnless(PACKAGE.is_dir(), 'local converted Blood Gulch package missing')
    def test_real_graphical_game_runs_plain_and_captures_frame(self):
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO_', 'CHUPA_'))}
        plain = subprocess.run([str(self.binary), '--hidden', '--frames', '2', str(PACKAGE)],
                               cwd=ROOT, env=env, capture_output=True, text=True, timeout=90)
        self.assertEqual(plain.returncode, 0, plain.stdout + plain.stderr)
        self.assertIn('71 scenario starts; #22 at', plain.stdout)
        capture = Path(self.tmp.name) / 'frame.bmp'
        rendered = subprocess.run(
            [str(self.binary), '--hidden', '--frames', '2', '--capture', str(capture),
             str(PACKAGE)], cwd=ROOT, env=env, capture_output=True, text=True, timeout=90)
        self.assertEqual(rendered.returncode, 0, rendered.stdout + rendered.stderr)
        self.assertIn('71 scenario starts; #22 at', rendered.stdout)
        self.assertTrue(capture.is_file())
        data = capture.read_bytes()
        self.assertGreater(len(data), 1024 * 1024)
        self.assertEqual(data[:2], b'BM')
        width, height = struct.unpack_from('<ii', data, 18)
        self.assertGreaterEqual(width, 960)
        self.assertGreaterEqual(height, 540)
        bits = struct.unpack_from('<H', data, 28)[0]
        self.assertIn(bits, (24, 32))
        offset = struct.unpack_from('<I', data, 10)[0]
        colors = set()
        for y in range(0, abs(height), max(1, abs(height) // 32)):
            row = offset + y * ((width * 3 + 3) & ~3)
            for x in range(0, width, max(1, width // 32)):
                colors.add(data[row + x * 3:row + x * 3 + 3])
        self.assertGreater(len(colors), 24, 'captured frame is missing scene detail')


if __name__ == '__main__':
    unittest.main()
