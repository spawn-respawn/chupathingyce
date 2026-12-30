"""Build and exercise the Blood-native graphical game without configure.py/Ninja."""
import json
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
# Frontend-only installations also create standalone/, without a converted world.
HAS_WORLD = (PACKAGE / 'world/bloodgulch.map').is_file()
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
        subprocess.run(['blood', 'build', 'source_blood', '-o', str(cls.binary)],
                       cwd=ROOT, check=True, timeout=240)
        cls.symbols = subprocess.check_output(['nm', '-gU', str(cls.binary)], text=True)

    def test_executable_exports_only_entry_and_required_host_bridge(self):
        names = [line.split()[-1] for line in self.symbols.splitlines() if line.strip()]
        self.assertIn('_main', names)
        self.assertFalse(any('chupa_blood_' in name for name in names),
                         'native executable must not export compatibility FFI wrappers')
        self.assertEqual(set(names), {'__mh_execute_header', '_main',
                                      '_chupa_host_render_policy'})

    @unittest.skipUnless(HAS_WORLD and SOUND_MAP.is_file(), 'local Xbox map missing')
    def test_scenario_uses_map_starts_without_preview_files(self):
        root = Path(self.tmp.name) / 'surface'
        root.mkdir()
        catalog = json.loads((PACKAGE / 'catalog.json').read_text())
        section, = catalog['worlds']['world/bloodgulch.map']
        for key in ('objects', 'spawns'):
            del catalog['assets'][section.pop(key)]
        for ref in [section['geometry'], *section['collision']]:
            name = catalog['assets'][ref]['file']
            (root / name).symlink_to(PACKAGE / name)
        (root / 'catalog.json').write_text(json.dumps(catalog))
        command = [str(self.binary), str(root), '--smoke', '--scenario-map']
        result = subprocess.run(command + [str(SOUND_MAP)], cwd=ROOT, capture_output=True,
                                text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('2 assault rifle placements', result.stdout)
        self.assertIn('16 eligible Slayer starts on BSP 0', result.stdout)
        self.assertIn('16 selectable starts settled and reset', result.stdout)
        self.assertIn('71 scenario starts; #36 at 42.910', result.stdout)
        self.assertIn('walk and camera passed without preview encounter', result.stdout)
        self.assertNotIn('Picked up', result.stdout)

        # Move the first eligible selector one record forward in the map.
        # The same geometry must now spawn at #37, not the fixture's #22.
        raw = SOUND_MAP.read_bytes()
        size, _, index = struct.unpack_from('<III', raw, 8)
        data = bytearray(raw if len(raw) == size else raw[:2048] + zlib.decompress(raw[2048:]))
        first = index + 36
        address, scenario_id = struct.unpack_from('<II', data, index)
        base = address - first
        entry = first + (scenario_id & 0xffff) * 32
        scenario = struct.unpack_from('<I', data, entry + 20)[0] - base
        count, pointer = struct.unpack_from('<II', data, scenario + 852)
        starts = pointer - base
        changed = root / 'changed.map'
        # Move one actual rifle to the start and vary its magazine capacity.
        # The scenario smoke presses interact, then fire, without teleporting.
        equipment = struct.unpack_from('<I', data, scenario + 904)[0] - base
        rifle = equipment + 2 * 144
        original = data[rifle + 64:rifle + 76]
        spawn = starts + 36 * 52
        data[rifle + 64:rifle + 76] = data[spawn:spawn + 12]

        def tag_root(at):
            slot = struct.unpack_from('<H', data, at)[0]
            return struct.unpack_from('<I', data, first + slot * 32 + 20)[0] - base

        collection = tag_root(rifle + 92)
        option = struct.unpack_from('<I', data, collection + 4)[0] - base
        weapon = tag_root(option + 48)
        magazine = struct.unpack_from('<I', data, weapon + 1268)[0] - base
        struct.pack_into('<h', data, magazine + 10, 17)
        changed.write_bytes(data)
        result = subprocess.run(command + [str(changed)], cwd=ROOT, capture_output=True,
                                text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('Picked up assault rifle: 17 rounds', result.stdout)
        self.assertIn('fired rifle, 16 rounds left', result.stdout)
        data[rifle + 64:rifle + 76] = original
        struct.pack_into('<4h', data, starts + 36 * 52 + 20, 1, 0, 0, 0)
        changed.write_bytes(data)
        result = subprocess.run(command + [str(changed)], cwd=ROOT, capture_output=True,
                                text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('71 scenario starts; #37 at 29.270', result.stdout)
        for i in range(count):
            struct.pack_into('<4h', data, starts + i * 52 + 20, 1, 0, 0, 0)
        changed.write_bytes(data)
        result = subprocess.run(command + [str(changed)], cwd=ROOT, capture_output=True,
                                text=True, timeout=90)
        self.assertEqual(result.returncode, 1)
        self.assertIn('no eligible start', result.stdout)

    @unittest.skipUnless(HAS_WORLD and SOUND_MAP.is_file(), 'local Xbox map missing')
    def test_menu_and_hud_reach_metal_readback(self):
        def sample(mode, x, y):
            capture = Path(self.tmp.name) / f'{mode}.bmp'
            result = subprocess.run([str(self.binary), mode, '--hidden', '--frames', '3',
                                     '--capture', str(capture)], cwd=ROOT, capture_output=True,
                                    text=True, timeout=90)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual('frontend: main menu' in result.stdout, mode == '--menu')
            data = capture.read_bytes()
            width, height = struct.unpack_from('<ii', data, 18)
            stride = struct.unpack_from('<H', data, 28)[0] // 8
            row = (width * stride + 3) & ~3
            offset = struct.unpack_from('<I', data, 10)[0]
            at = offset + (height - 1 - y * height // 720) * row + (x * width // 1280) * stride
            return tuple(data[at:at + 3])

        # The menu uses the original converted Halo menu art; the play pass
        # still verifies the HUD shield bar reaches Metal readback.
        sample('--menu', 0, 0)
        menu = Path(self.tmp.name) / '--menu.bmp'
        self.assertGreater(menu.stat().st_size, 1024 * 1024)
        data = menu.read_bytes()
        self.assertEqual(data[:2], b'BM')
        blue, green, red = sample('--play', 1050, 56)
        self.assertGreater(blue, 230)
        self.assertGreater(green, red + 70)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/a10.map').is_file(),
                         'local a10.map missing')
    def test_default_game_uses_raw_campaign_map_and_renders(self):
        capture = Path(self.tmp.name) / 'campaign.bmp'
        result = subprocess.run([str(self.binary), '--hidden', '--frames', '3',
                                 '--capture', str(capture)], cwd=ROOT, capture_output=True,
                                text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('menu: loading raw map', result.stdout)
        self.assertIn('campaign: 1 solo start on BSP 0', result.stdout)
        self.assertIn('frontend: main menu', result.stdout)
        self.assertGreater(capture.stat().st_size, 1024 * 1024)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/d40.map').is_file(),
                         'local campaign maps missing')
    def test_all_ten_campaign_maps_validate_scripts_cinematics_bsps_checkpoint_and_save(self):
        levels = ['a10', 'a30', 'a50', 'b30', 'b40', 'c10', 'c20', 'c40', 'd20', 'd40']
        for index, name in enumerate(levels):
            save = Path(self.tmp.name) / f'campaign-{name}.bin'
            result = subprocess.run(
                [str(self.binary), '--campaign-map',
                 str(ROOT / f'build/all-maps-bc1-test/source/{name}.map'),
                 '--smoke', '--save-file', str(save)],
                cwd=ROOT, capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn(f'campaign: level {index} ', result.stdout)
            self.assertIn('campaign integration:', result.stdout)
            self.assertIn('checkpoint=ok save=ok', result.stdout)
            # The profile block records this mission's normal-difficulty bit.
            self.assertTrue(save.is_file(), name)
            self.assertEqual(save.read_bytes()[28 + index], 2, name)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/a10.map').is_file(),
                         'local a10.map missing')
    def test_campaign_checkpoint_persists_across_relaunch_and_menu_keeps_it(self):
        save = Path(self.tmp.name) / 'checkpoint-progress.bin'
        sidecar = Path(str(save) + '.checkpoint')
        command = [str(self.binary), '--campaign-map',
                   str(ROOT / 'build/all-maps-bc1-test/source/a10.map'),
                   '--play', '--hidden', '--frames', '2', '--save-file', str(save)]
        first = subprocess.run(command, cwd=ROOT, capture_output=True, text=True,
                               timeout=120)
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        self.assertTrue(sidecar.is_file())
        saved_image = sidecar.read_bytes()
        self.assertEqual(len(saved_image), 4428)

        # Opening the default menu uses a campaign backdrop world; quitting it
        # must not overwrite the persisted checkpoint with the menu map.
        menu = subprocess.run(
            [str(self.binary), '--hidden', '--frames', '2', '--save-file', str(save)],
            cwd=ROOT, capture_output=True, text=True, timeout=120)
        self.assertEqual(menu.returncode, 0, menu.stdout + menu.stderr)
        self.assertEqual(sidecar.read_bytes(), saved_image)

        second = subprocess.run(command, cwd=ROOT, capture_output=True, text=True,
                                timeout=120)
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertIn('campaign: loaded persisted checkpoint', second.stdout)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/d40.map').is_file(),
                         'local campaign maps missing')
    def test_campaign_completion_transitions_all_ten_levels_and_persists_profile(self):
        save = Path(self.tmp.name) / 'campaign-progress.bin'
        result = subprocess.run(
            [str(self.binary), '--campaign-map',
             str(ROOT / 'build/all-maps-bc1-test/source/a10.map'),
             '--play', '--hidden', '--auto-win', '--frames', '350',
             '--save-file', str(save)],
            cwd=ROOT, capture_output=True, text=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('campaign: all ten levels complete', result.stdout)
        for level in range(1, 10):
            self.assertIn(f'campaign: level {level} ', result.stdout)
        self.assertTrue(save.is_file())
        self.assertEqual(list(save.read_bytes()[28:38]), [2] * 10)
        # A fresh process loads the completed profile, applies it to the new
        # map and writes it back without losing the completion bits.
        again = subprocess.run(
            [str(self.binary), '--campaign-map',
             str(ROOT / 'build/all-maps-bc1-test/source/a10.map'),
             '--play', '--hidden', '--frames', '1', '--save-file', str(save)],
            cwd=ROOT, capture_output=True, text=True, timeout=120)
        self.assertEqual(again.returncode, 0, again.stdout + again.stderr)
        self.assertEqual(list(save.read_bytes()[28:38]), [2] * 10)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/a10.map').is_file(),
                         'local a10.map missing')
    def test_campaign_map_starts_without_a_converted_package(self):
        result = subprocess.run([str(self.binary), '--campaign-map',
                                 str(ROOT / 'build/all-maps-bc1-test/source/a10.map'),
                                 '--smoke'], cwd=ROOT, capture_output=True, text=True,
                                timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('campaign: 1 solo start on BSP 0', result.stdout)
        self.assertNotIn('build/campaign/a10', result.stdout)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map').is_file(),
                         'local Blood Gulch missing')
    def test_raw_gameplay_renders_and_shuts_down_without_preview_world(self):
        capture = Path(self.tmp.name) / 'local.bmp'
        result = subprocess.run([str(self.binary), '--local-map',
                                 'build/all-maps-bc1-test/source/bloodgulch.map', '--play',
                                 '--hidden', '--frames', '5', '--capture', str(capture)],
                                cwd=ROOT, capture_output=True, text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn('frontend: main menu', result.stdout)
        self.assertIn('audio: map playback drained', result.stdout)
        self.assertGreater(capture.stat().st_size, 1024 * 1024)

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/beavercreek.map').is_file(),
                         'local multiplayer maps missing')
    def test_raw_local_match_uses_selected_map(self):
        result = subprocess.run([str(self.binary), '--local-map',
                                 str(ROOT / 'build/all-maps-bc1-test/source/beavercreek.map'),
                                 '--smoke'], cwd=ROOT, capture_output=True, text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('22 eligible Slayer starts on BSP 0', result.stdout)
        self.assertNotIn('bloodgulch', result.stdout.lower())

    @unittest.skipUnless(HAS_WORLD and SOUND_MAP.is_file(), 'local Xbox map missing')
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

    @unittest.skipUnless(HAS_WORLD and SOUND_MAP.is_file(), 'local Xbox map missing')
    def test_invalid_tag_buffer_table_rejects_map_before_playback(self):
        raw = SOUND_MAP.read_bytes()
        size, _, index = struct.unpack_from('<III', raw, 8)
        data = bytearray(raw if len(raw) == size else raw[:2048] + zlib.decompress(raw[2048:]))
        # The audio parser never reads vertex buffers. Only the full cache
        # validator should notice this invalid table pointer.
        self.assertGreater(struct.unpack_from('<I', data, index + 16)[0], 0)
        struct.pack_into('<I', data, index + 20, 0)
        broken = Path(self.tmp.name) / 'invalid-vertex-table.map'
        broken.write_bytes(data)
        result = subprocess.run([str(self.binary), str(PACKAGE), '--smoke', '--sound-map',
                                 str(broken)], cwd=ROOT, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('invalid or incomplete sound bank', result.stdout)
        self.assertNotIn('indexed permutations', result.stdout)

    @unittest.skipUnless(HAS_WORLD and SOUND_MAP.is_file(), 'local Xbox map missing')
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

    @unittest.skipUnless(HAS_WORLD, 'local converted Blood Gulch package missing')
    def test_converted_cues_smoke_without_sound_map(self):
        result = subprocess.run([str(self.binary), str(PACKAGE), '--smoke'], cwd=ROOT,
                                capture_output=True, text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('audio: 4 indexed permutations', result.stdout)
        self.assertIn('render: camera and encounter poses passed', result.stdout)
        self.assertIn('audio: overlapping encounter voices mixed and drained', result.stdout)
        self.assertIn('world: scenario spawn, walk, pickup, fire and damage passed', result.stdout)

    @unittest.skipUnless(HAS_WORLD and OBJECT_CATALOG.is_file(),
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

    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map').is_file(),
                         'local Blood Gulch map missing')
    def test_separate_host_and_client_processes_replicate_match_and_disconnect(self):
        import socket
        import time
        probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
        probe.close()
        host_log = Path(self.tmp.name) / 'host.log'
        client_log = Path(self.tmp.name) / 'client.log'
        command = [str(self.binary), '--local-map',
                   str(ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map')]
        host = subprocess.Popen(command + ['--host', '--port', str(port),
                                           '--countdown', '100', '--hidden',
                                           '--frames', '1800', '--net-auto'],
                                cwd=ROOT, stdout=host_log.open('w'),
                                stderr=subprocess.STDOUT)
        try:
            deadline = time.time() + 15
            while time.time() < deadline:
                if host.poll() is not None:
                    self.fail('host exited before listening: ' + host_log.read_text())
                if 'network: hosting on port' in host_log.read_text():
                    break
                time.sleep(0.05)
            else:
                self.fail('host did not start listening: ' + host_log.read_text())
            client = subprocess.run(command + ['--join', f'127.0.0.1:{port}',
                                               '--hidden', '--frames', '4000',
                                               '--net-auto'],
                                    cwd=ROOT, capture_output=True, text=True,
                                    timeout=45)
            self.assertEqual(client.returncode, 0, client.stdout + client.stderr)
            client_log.write_text(client.stdout + client.stderr)
            host.wait(timeout=45)
        finally:
            if host.poll() is None:
                host.kill()
                host.wait()
        host_text = host_log.read_text()
        client_text = client_log.read_text()
        self.assertEqual(host.returncode, 0, host_text)
        self.assertIn('network: client joined', host_text)
        self.assertIn('network: match started role=host players=2', host_text)
        self.assertIn('network: remote 1 pos=', host_text)
        self.assertIn('network: score ', host_text)
        self.assertIn('damage_reports=', host_text)
        self.assertIn('network: match started role=client', client_text)
        self.assertIn('network: remote 0 pos=', client_text)
        self.assertIn('network: disconnected', client_text)
        self.assertIn('network: summary role=2 started=1', client_text)
        self.assertRegex(host_text, r'damage_reports=[1-9]')
        self.assertRegex(host_text, r'local_score=[1-9]')

    @unittest.skipUnless(HAS_WORLD, 'local converted Blood Gulch package missing')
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
