"""Exercise the C shell with freshly imported or preconverted resource banks."""
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / 'build/chupa'
IMPORT = ROOT / 'build/chupa-import'
BANKS = ('pixels', 'samples', 'structures', 'tags')


@unittest.skipUnless(shutil.which('cc'), 'requires a C compiler')
class ResourceCatalogs(unittest.TestCase):
    def check_catalog(self, kind):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp)/'catalog'
            directory = 'source_blood/assets/media/v5' if kind in ('bitmap', 'sample') else 'source_blood/halo_chupa'
            subprocess.run(['cc', '-std=gnu11', '-Wall', '-Wextra', '-Werror',
                            f'tools/tests/{kind}_catalog_test.c', f'{directory}/{kind}_catalog.c',
                            'engine/assets/asset_source.c',
                            *(['port/linux/game/media_catalog.c'] if kind in ('bitmap', 'sample') else []),
                            *(['engine/physics/bsp_query.c', '-lm'] if kind == 'bsp' else []),
                            '-o', binary], cwd=ROOT, check=True, timeout=30)
            subprocess.run([binary], check=True, timeout=10)

    def test_bitmap_ranges(self):
        self.check_catalog('bitmap')

    def test_sample_ranges(self):
        self.check_catalog('sample')

    def test_model_rigs_and_clips(self):
        self.check_catalog('model')

    def test_object_definitions(self):
        self.check_catalog('object')

    def test_bsp_sections(self):
        self.check_catalog('bsp')


@unittest.skipUnless(os.getenv('CHUPA_TEST_MAPS') or os.getenv('CHUPA_TEST_BANKS'),
                     'set CHUPA_TEST_MAPS or CHUPA_TEST_BANKS')
class ConvertedShell(unittest.TestCase):
    @classmethod
    def setUpClass(cls, levels=('ui', 'bloodgulch')):
        banks = os.getenv('CHUPA_TEST_BANKS')
        if banks and os.getenv('CHUPA_TEST_MAPS'):
            raise ValueError('set only one of CHUPA_TEST_BANKS and CHUPA_TEST_MAPS')
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        cls.saves = cls.root/'saves'
        cls.saves.mkdir()
        if banks:
            # Never link the originals: the corruption test writes to ui/tags.
            for level in levels:
                (cls.root/level).mkdir()
                for name in ('index', *BANKS):
                    shutil.copyfile(Path(banks)/level/name, cls.root/level/name)
        else:
            maps = Path(os.environ['CHUPA_TEST_MAPS']).resolve()
            subprocess.run([IMPORT, cls.root, *(maps/f'{level}.map' for level in levels)], cwd=cls.root,
                           check=True, timeout=30)
        cls.env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO_', 'CHUPA_'))}
        cls.env.update(HALO_SAVE_ROOT=str(cls.saves), HALO_RENDERER='gl', HALO_NET_ONLINE='false',
                       HALO_NET_LIST_GAMES='false', HALO_NET_REPORT_GAMES='false', HALO_NET_ALLOW_UPNP='false',
                       HALO_NET_ADDRESS='127.0.0.1', HALO_NET_BROADCAST='127.0.0.1', HALO_DISPLAY_MODE='windowed',
                       HALO_WINDOW_SIZE='1280x720', HALO_STEAM_DISCOVERY='false', HALO_CRASH_REPORTS='no')

    def launch(self, seconds, **options):
        self.assertFalse((self.root/'maps').exists())
        result = subprocess.run([APP, self.root], cwd=self.root, timeout=seconds+25, check=False,
                                env=dict(self.env, HALO_EXIT_AFTER=str(seconds), **options),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(result.returncode, 0, result.stdout[-2000:])
        self.assertIn('loaded ui from verified resource banks', result.stdout)
        self.assertIn('widgets,', result.stdout)
        self.assertIn('exiting after debug.exit_after', result.stdout)
        return result.stdout

    def test_banks(self):
        for name in ('ui', 'bloodgulch'):
            level = self.root/name
            index = (level/'index').read_bytes()
            self.assertEqual(len(index), 220)
            self.assertEqual(index[:4], b'CHB1')
            self.assertEqual(struct.unpack_from('<I', index, 68)[0], 2 if name == 'ui' else 1)
            self.assertEqual(index[4:36].split(b'\0')[0], name.encode())
            for i, bank in enumerate(BANKS):
                data = (level/bank).read_bytes()
                self.assertEqual(len(data), struct.unpack_from('<I', index, 76+i*4)[0])
                self.assertEqual(hashlib.sha256(data).digest(), index[92+i*32:124+i*32])

    def test_invalid_index(self):
        path = self.root/'ui/index'
        data = path.read_bytes()
        try:
            for case, damaged in [('magic', b'CHB2'+data[4:]), ('short', data[:-1]),
                                  ('long', data+b'\0'), ('big endian', data[:68]+struct.pack('>I', 2)+data[72:]),
                                  ('overflow', data[:76]+struct.pack('<I', 0xffffffff)+data[80:])]:
                with self.subTest(case=case):
                    path.write_bytes(damaged)
                    result = subprocess.run([APP, '--smoke', self.root], cwd=self.root, env=self.env,
                                            timeout=15, check=False, capture_output=True, text=True)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn('import ui.map', result.stderr)
        finally:
            path.write_bytes(data)

    def check_invalid_catalog(self, kind, offset, bank='tags'):
        slot = BANKS.index(bank)
        path = self.root/'ui'/BANKS[slot]
        index = self.root/'ui/index'
        data, header = path.read_bytes(), index.read_bytes()
        damaged = data[:offset]+struct.pack('<I', 0xffffffff)+data[offset+4:]
        digest = 92 + 32*slot
        try:
            path.write_bytes(damaged)
            index.write_bytes(header[:digest]+hashlib.sha256(damaged).digest()+header[digest+32:])
            result = subprocess.run([APP, '--smoke', self.root], cwd=self.root, env=self.env,
                                    timeout=15, check=False, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn(f'invalid {kind} catalog for ui', result.stderr)
            self.assertNotIn('loaded ui from verified resource banks', result.stderr)
        finally:
            path.write_bytes(data)
            index.write_bytes(header)

    def test_invalid_bsp_root_with_matching_hash(self):
        self.check_invalid_catalog('BSP', 0, bank='structures')

    def test_invalid_bitmap_directory_with_matching_hash(self):
        self.check_invalid_catalog('bitmap', 12)

    def test_invalid_sample_directory_with_matching_hash(self):
        tags = (self.root/'ui/tags').read_bytes()
        base = struct.unpack_from('<I', tags)[0] - 36
        count = struct.unpack_from('<I', tags, 12)[0]
        sound = next(i for i in range(36, 36 + 32*count, 32) if tags[i:i+4] == b'!dns')
        definition = struct.unpack_from('<I', tags, sound+20)[0] - base
        self.check_invalid_catalog('sample', definition+152)  # impossible pitch range count

    def test_every_bank_digest_is_checked(self):
        path = self.root/'ui/index'
        data = path.read_bytes()
        try:
            for slot, bank in enumerate(BANKS):
                with self.subTest(bank=bank):
                    damaged = bytearray(data)
                    damaged[92 + 32*slot + 31] ^= 1
                    path.write_bytes(damaged)
                    result = subprocess.run([APP, '--smoke', self.root], cwd=self.root, env=self.env,
                                            timeout=15, check=False, capture_output=True, text=True)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn('damaged resources for ui', result.stderr)
                    self.assertNotIn('loaded ui from verified resource banks', result.stderr)
        finally:
            path.write_bytes(data)

    def test_corruption_is_rejected_before_video(self):
        path = self.root/'ui/tags'
        data = path.read_bytes()
        try:
            for case, damaged in [('checksum', data[:-1]+bytes([data[-1] ^ 1])),
                                  ('truncated', data[:-1]), ('trailing byte', data+b'\0')]:
                with self.subTest(case=case):
                    path.write_bytes(damaged)
                    result = subprocess.run([APP, '--smoke', self.root], cwd=self.root, env=self.env,
                                            timeout=15, check=False, capture_output=True, text=True)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn('damaged resources for ui', result.stderr)
        finally:
            path.write_bytes(data)

    def test_live_menu(self):
        frames = self.root/'frames'
        frames.mkdir()
        self.launch(6, HALO_SCREENSHOT_DIR=str(frames), HALO_SCREENSHOT_EVERY='60')
        shots = sorted(frames.glob('frame*.bmp'))[1:]
        self.assertGreaterEqual(len(shots), 2)
        self.assertNotEqual(shots[0].read_bytes(), shots[-1].read_bytes())
        self.assertFalse((self.root/'frontend').exists())

    def local_game(self, **options):
        log = self.launch(15, HALO_NETWORK_TEST='host:bloodgulch:slayer', HALO_NETWORK_TEST_START='2',
                          HALO_SOLO_GAME='1', **options)
        self.assertIn('loaded bloodgulch from verified resource banks', log)
        self.assertIn('network test: tick 30 player 0:', log)
        return log

    def test_local_game(self):
        self.local_game()

    @unittest.skipUnless(os.getenv('CHUPA_TEST_LIVE_LEVELS'), 'requires --chupa-live and a live GLB')
    def test_live_metal_fallback(self):
        missing = self.root/'missing-levels'
        log = self.local_game(CHUPA_LIVE_LEVELS=str(missing), CHUPA_LIVE_TRACE='1')
        self.assertEqual(log.count('Chupa live disabled:'), 1, log[-2000:])
        after_failure = log.split('Chupa live disabled:', 1)[1]
        self.assertIn('Chupa fallback: OpenGL presented tick=', after_failure)
        self.assertNotIn('Chupa live: bloodgulch', after_failure)

    @unittest.skipUnless(os.getenv('CHUPA_TEST_LIVE_LEVELS'), 'requires --chupa-live and a live GLB')
    def test_live_definition_mismatch(self):
        levels = self.root/'mismatched'
        levels.mkdir()
        name = 'bloodgulch-00.glb'
        data = bytearray((Path(os.environ['CHUPA_TEST_LIVE_LEVELS'])/name).read_bytes())
        size = struct.unpack_from('<I', data, 12)[0]
        views = json.loads(data[20:20+size])['bufferViews']
        binary = 20+size+8
        # Keep the slot and rig streams internally consistent, but refer to a
        # definition that cannot be in the converted level's tag directory.
        original = None
        for view in views:
            if view.get('name') not in ('CHUPA_bindings_1', 'CHUPA_rigs_1'):
                continue
            start = binary+view.get('byteOffset', 0)
            for pos in range(start, start+view['byteLength'], 12):
                tag = struct.unpack_from('<f', data, pos)[0]
                if original is None:
                    original = tag
                if tag == original:
                    struct.pack_into('<f', data, pos, 65535)
        self.assertIsNotNone(original)
        (levels/name).write_bytes(data)
        log = self.local_game(CHUPA_LIVE_LEVELS=str(levels), CHUPA_LIVE_TRACE='1')
        self.assertIn('Live binding does not match converted object 65535', log, log[-2000:])
        self.assertIn('Chupa fallback: OpenGL presented', log.split('Chupa live disabled:', 1)[1])

    @unittest.skipUnless(os.getenv('CHUPA_TEST_LIVE_LEVELS'), 'requires --chupa-live and a live GLB')
    def test_live_metal(self):
        levels = self.root/'live'
        levels.mkdir()
        name = 'bloodgulch-00.glb'
        shutil.copyfile(Path(os.environ['CHUPA_TEST_LIVE_LEVELS'])/name, levels/name)
        with (levels/name).open('rb') as stream:
            stream.seek(12)
            size, kind = struct.unpack('<I4s', stream.read(8))
            self.assertEqual(kind, b'JSON')
            doc = json.loads(stream.read(size))
            skinned = bool(doc.get('skins'))
            bindings = next(v for v in doc['bufferViews'] if v.get('name') == 'CHUPA_bindings_1')
            stream.seek(20+size+8+bindings.get('byteOffset', 0))
            slots = list(struct.iter_unpack('<3f', stream.read(bindings['byteLength'])))
        # Derive expected categories independently of the renderer. Old GLBs bind only vehicles.
        tags = (self.root/'bloodgulch/tags').read_bytes()
        categories = {tags[36+32*int(tag):40+32*int(tag)] for tag, _, _ in slots}
        log = self.local_game(CHUPA_LIVE_LEVELS=str(levels), CHUPA_LIVE_TRACE='1', MTL_DEBUG_LAYER='1',
                              CHUPA_TEXTURE_TRACE='1')
        if any(image.get('mimeType') == 'image/ktx2' for image in doc['images']):
            levels_uploaded = 1  # white fallback
            with (levels/name).open('rb') as stream:
                for image in doc['images']:
                    self.assertEqual(image['mimeType'], 'image/ktx2')
                    view = doc['bufferViews'][image['bufferView']]
                    stream.seek(20+size+8+view.get('byteOffset', 0)+40)
                    levels_uploaded += struct.unpack('<I', stream.read(4))[0]
            self.assertIn(f"Metal textures: count={len(doc['images'])+1} uploaded_levels={levels_uploaded} ", log)
        self.assertNotIn('Chupa live disabled:', log, log[-2000:])
        frames = dict(re.findall(r'Chupa live: bloodgulch tick=(\d+) eye=(\S+) '
                                 r'draws=[1-9]\d* vehicles=[1-9]\d*', log))
        self.assertGreater(len(frames), 1, log[-2000:])
        samples = re.findall(r'Chupa live: bloodgulch tick=(\d+) .* vehicles=(\d+) posed=(\d+) skinned=(\d+)', log)
        self.assertEqual({tick for tick, vehicles, _, _ in samples if int(vehicles)}, set(frames))
        for tick, vehicles, posed, draws in samples:
            self.assertEqual(int(posed), int(vehicles) if skinned else 0, f'tick {tick}')
            self.assertEqual(int(draws) > 0, skinned and int(vehicles) > 0, f'tick {tick}')
        for kind, category in ((b'necs', 'scenery'), (b'piqe', 'pickups')):
            ticks = re.findall(rf'Chupa live: bloodgulch tick=(\d+) .* {category}=[1-9]\d*', log)
            if kind in categories:
                self.assertGreater(len(set(ticks)), 1, f'No sustained live {category}')
            else:
                self.assertFalse(ticks, f'Unexpected {category} in vehicle-only export')
        live = log.split('Chupa live: bloodgulch', 1)[1]
        self.assertNotIn('Chupa fallback: OpenGL presented', live, live[-2000:])
        cameras = dict(re.findall(r'network test: tick (\d+) .* local 0 camera \(([^)]+)\)', log))
        common = frames.keys() & cameras.keys()
        self.assertTrue(common, 'No rendered frame shared a tick with a simulation camera sample')
        # Compare the latest stationary view. Simulation logs round to 0.1 world units.
        tick = max(common, key=int)
        x, y, z = map(float, cameras[tick].split())
        eye = tuple(map(float, frames[tick].split(',')))
        for actual, expected in zip(eye, (y, x, z), strict=True):
            self.assertAlmostEqual(actual, expected * 3.048, delta=0.16, msg=f'tick {tick}')
