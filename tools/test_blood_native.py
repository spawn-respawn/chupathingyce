"""Build and exercise the Blood-native graphical game without configure.py/Ninja."""
import os
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = ROOT / 'build/bg-demo/standalone'
SOUND_MAP = ROOT / 'build/bg-demo/input/bloodgulch.map'
OBJECT_CATALOG = ROOT / 'build/bg-demo/objects/objects.json'


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood native executable targets macOS arm64')
@unittest.skipUnless(shutil.which('blood'), 'blood compiler not found')
class BloodNativeExecutableTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix='chupa-native-test-')
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.binary = Path(cls.tmp.name) / 'chupa-native'
        subprocess.run(['blood', 'build', 'games/halo_blood/app', '-o', str(cls.binary)],
                       cwd=ROOT, check=True, timeout=240)
        cls.symbols = subprocess.check_output(['nm', '-gU', str(cls.binary)], text=True)

    def test_executable_exports_only_entry_and_required_host_bridge(self):
        names = [line.split()[-1] for line in self.symbols.splitlines() if line.strip()]
        self.assertIn('_main', names)
        self.assertFalse(any('chupa_blood_' in name for name in names),
                         'native executable must not export compatibility FFI wrappers')
        self.assertEqual(set(names), {'__mh_execute_header', '_main',
                                      '_chupa_host_render_policy'})

    @unittest.skipUnless(PACKAGE.is_dir() and SOUND_MAP.is_file(), 'local Xbox map missing')
    def test_real_sound_map_smoke_and_device_drain(self):
        command = [str(self.binary), str(PACKAGE), '--sound-map', str(SOUND_MAP)]
        for flags, message in [
            (['--smoke'], 'audio: overlapping encounter voices mixed and drained'),
            (['--hidden', '--frames', '8'], 'audio: map playback drained'),
        ]:
            result = subprocess.run(command + flags, cwd=ROOT, capture_output=True,
                                    text=True, timeout=90)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn(message, result.stdout)
            if '--smoke' in flags:
                self.assertIn('audio: 899 indexed permutations', result.stdout)
                self.assertIn('announcer retired, ambience transitioned and faded', result.stdout)

    @unittest.skipUnless(PACKAGE.is_dir() and SOUND_MAP.is_file(), 'local Xbox map missing')
    def test_cyclic_sound_chain_is_rejected_without_fallback(self):
        raw = SOUND_MAP.read_bytes()
        size, _, index = struct.unpack_from('<III', raw, 8)
        data = bytearray(raw if len(raw) == size else raw[:2048] + zlib.decompress(raw[2048:]))
        self.assertEqual(len(data), size)

        def word(at):
            return struct.unpack_from('<I', data, at)[0]

        first = index + 36
        base = word(index) - first
        for tag in range(first, first + word(index + 12) * 32, 32):
            name = word(tag + 16) - base
            if data.startswith(rb'sound\sfx\weapons\assault rifle\fire' + b'\0', name):
                definition = word(tag + 20) - base
                pitch = word(definition + 156) - base
                record = word(pitch + 64) - base
                struct.pack_into('<h', data, record + 42, 0)
                break
        else:
            self.fail('missing rifle sound')
        broken = Path(self.tmp.name) / 'cycle.map'
        broken.write_bytes(data)
        failed = subprocess.run([str(self.binary), str(PACKAGE), '--smoke', '--sound-map',
                                 str(broken)], cwd=ROOT, capture_output=True, timeout=30)
        self.assertEqual(failed.returncode, 1)

    @unittest.skipUnless(PACKAGE.is_dir(), 'local converted Blood Gulch package missing')
    def test_converted_cues_smoke_without_sound_map(self):
        result = subprocess.run([str(self.binary), str(PACKAGE), '--smoke'], cwd=ROOT,
                                capture_output=True, text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('audio: 4 indexed permutations', result.stdout)
        self.assertIn('audio: overlapping encounter voices mixed and drained', result.stdout)
        self.assertIn('world: scenario spawn, walk, pickup, fire and damage passed', result.stdout)

    @unittest.skipUnless(PACKAGE.is_dir() and OBJECT_CATALOG.is_file(),
                         'local offline object catalog missing')
    def test_object_catalog_wires_into_world_load(self):
        command = [str(self.binary), str(PACKAGE), '--smoke',
                   '--object-catalog', str(OBJECT_CATALOG)]
        valid = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=90)
        self.assertEqual(valid.returncode, 0, valid.stdout + valid.stderr)
        self.assertIn('world: scenario spawn, walk, pickup, fire and damage passed',
                      valid.stdout)
        broken = Path(self.tmp.name) / 'objects-invalid.json'
        broken.write_text('{"version":1,"objects":{"tag/weap/a":{"type":"bipd",'
                          '"path":"a","fields":{"obje_attrs":{"object_type":{"value":2},'
                          '"flags":{"bits":0},"forced_shader_permutation_index":0}}}}}',
                          encoding='utf-8')
        rejected = subprocess.run(
            [str(self.binary), str(PACKAGE), '--smoke', '--object-catalog', str(broken)],
            cwd=ROOT, capture_output=True, text=True, timeout=30)
        self.assertEqual(rejected.returncode, 1)
        self.assertIn('invalid object definitions catalog', rejected.stdout)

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
