"""Blood-native world geometry/GLB, hulls, manifest and existing loader checks."""
import hashlib
import json
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_shell_blood.a'
IMPORT = ROOT / 'build/chupa-import'
PROBE = ROOT / 'tools/tests/blood/world_package_pipeline.c'
sys.path.insert(0, str(ROOT / 'tools'))
import test_blood_bsp_glb as media_fixture  # noqa: E402
import world_loader  # noqa: E402

STUB = media_fixture.STUB


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
class BloodWorldTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        (cls.root / 'stub.c').write_text(STUB)
        (cls.root / 'loader_stub.c').write_text(STUB.split('uint64_t chupa_host_glb_alloc')[0])
        cls.probe = cls.root / 'world-package'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I.', '-Iengine', '-DCHUPA_BLOOD_GLB', str(PROBE),
                        'games/halo/assets/media/v5/blood_glb.c', str(cls.root / 'stub.c'),
                        str(ARCHIVE), '-lm', '-o', str(cls.probe)],
                       cwd=ROOT, check=True, timeout=120)
        cls.loader = cls.root / 'glb-loader'
        sources = [
            'tools/tests/blood/glb_loader_probe.c', 'engine/platform/glb.c',
            'engine/platform/glb_motion.c', 'engine/animation/pose.c',
            'engine/animation/quaternion_blend.c', 'engine/assets/asset_source.c',
            'engine/assets/media.c', 'games/halo/assets/media/modern_media.c',
            'games/halo/assets/media/media_catalog.c', str(cls.root / 'loader_stub.c'),
        ]
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-DCHUPA_BLOOD_GLB_LOADER=1',
                        '-I.', '-Iengine', '-Iport/third_party/stb', *sources,
                        str(ARCHIVE), '-lm', '-o', str(cls.loader)],
                       cwd=ROOT, check=True, timeout=120)
        cls.particle_probe = cls.root / 'particle-probe'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I.', '-Iengine', 'tools/tests/blood/particle_glb_probe.c',
                        str(cls.root / 'stub.c'), str(ARCHIVE), '-lm',
                        '-o', str(cls.particle_probe)],
                       cwd=ROOT, check=True, timeout=120)
        cls.live_probe = cls.root / 'world-live'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I.', '-Iengine', '-DCHUPA_BLOOD_GLB',
                        'tools/tests/blood/world_live_pipeline.c',
                        'games/halo/assets/media/v5/blood_glb.c',
                        str(cls.root / 'stub.c'), str(ARCHIVE), '-lm',
                        '-o', str(cls.live_probe)],
                       cwd=ROOT, check=True, timeout=120)

    def package(self, tags, pixels, structures, bank_start, map_name):
        out = Path(tempfile.mkdtemp(dir=self.root))
        for name, data in (('tags', tags), ('pixels', pixels), ('structures', structures)):
            (out / name).write_bytes(data)
        result = subprocess.run([str(self.probe), str(out / 'tags'), str(out / 'pixels'),
                                 str(out / 'structures'), str(bank_start), map_name, str(out)],
                                capture_output=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stderr)
        return out

    def test_synthetic_package_and_loader(self):
        tags, pixels, structures = media_fixture.fixture()
        out = self.package(tags, pixels, structures, media_fixture.BANK_START, 'demo.map')
        catalog = json.loads((out / 'catalog.json').read_bytes())
        self.assertEqual(catalog['version'], 1)
        world = catalog['worlds']['world/demo.map'][0]
        self.assertEqual(world['id'], 'world/demo.map/section/s0')
        self.assertEqual(len(world['collision']), 1)
        geom = out / 'geometry.glb'
        asset = catalog['assets'][world['geometry']]
        data = geom.read_bytes()
        self.assertEqual(asset['size'], len(data))
        self.assertEqual(asset['sha256'], hashlib.sha256(data).hexdigest())
        result = subprocess.run([sys.executable, '-S', str(ROOT / 'tools/world_loader.py'),
                                 str(out), 'world/demo.map'], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('1 collision blocks', result.stdout)
        self.assertIn('world/demo.map/section/s0', result.stdout)
        self.assertNotIn('spawns', catalog['worlds']['world/demo.map'][0])
        self.assertNotIn('objects', catalog['worlds']['world/demo.map'][0])
        self.assertIn('hulls', catalog['worlds']['world/demo.map'][0])
        run = subprocess.run([str(self.loader), str(geom)], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertIn('primitives=1 vertices=3 indices=3', run.stdout)

    @unittest.skipUnless(IMPORT.is_file(), 'build chupa-import with --with-blood')
    def test_local_bloodgulch_package(self):
        maps = ROOT / 'build/all-maps-bc1-test/source'
        if not (maps / 'bloodgulch.map').is_file():
            self.skipTest('missing local bloodgulch.map')
        if b'chupa_blood_halo_emit_bank' not in subprocess.check_output(['nm', '-gU', str(IMPORT)]):
            self.skipTest('chupa-import is the fallback build')
        converted = Path(tempfile.mkdtemp(dir=self.root)) / 'converted'
        converted.mkdir()
        subprocess.run([str(IMPORT), str(converted), str(maps / 'bloodgulch.map')],
                       cwd=ROOT, check=True, capture_output=True, timeout=60)
        level = converted / 'bloodgulch'
        index = (level / 'index').read_bytes()
        sizes = struct.unpack_from('<4I', index, 76)
        bank_start = 2048 + sizes[0] + sizes[1]
        out = self.package((level / 'tags').read_bytes(), (level / 'pixels').read_bytes(),
                           (level / 'structures').read_bytes(), bank_start, 'bloodgulch.map')
        catalog = json.loads((out / 'catalog.json').read_bytes())
        section = catalog['worlds']['world/bloodgulch.map'][0]
        self.assertEqual(section['id'], 'world/bloodgulch.map/section/s0')
        self.assertEqual(len(section['collision']), 1)
        self.assertEqual(section['spawns'], 'world/bloodgulch.map/section/s0/spawns')
        spawns = (out / 'world.spawn').read_bytes()
        self.assertEqual(len(spawns), 1988)
        self.assertEqual(hashlib.sha256(spawns).hexdigest(),
                         '11dcea562e9fb5f92d154a44a96cdf6f1e7efbd5ad908a4c7a6548513d626366')
        self.assertEqual(json.loads((out / 'catalog.json').read_bytes())['assets'][section['spawns']]['sha256'],
                         hashlib.sha256(spawns).hexdigest())
        geom = (out / 'geometry.glb').read_bytes()
        json_len = struct.unpack_from('<I', geom, 12)[0]
        doc = json.loads(geom[20:20 + json_len])
        self.assertEqual(len(doc['meshes'][0]['primitives']), 184)
        self.assertEqual(len(doc['images']), 95)
        self.assertIn('CHUPA_surface', doc['extensionsUsed'])
        self.assertTrue(any(m.get('extensions', {}).get('CHUPA_surface', {}).get('sky') == [1]
                            for m in doc['materials']))
        views = {v['name']: v for v in doc['bufferViews'] if v.get('name', '').startswith('CHUPA_')}
        self.assertEqual(set(views), {'CHUPA_planes_1', 'CHUPA_zones_1', 'CHUPA_suns_1',
                                      'CHUPA_lights_1', 'CHUPA_bindings_1', 'CHUPA_programs_1'})
        self.assertGreater(views['CHUPA_programs_1']['byteLength'], 0)
        self.assertGreaterEqual(sum('normalTexture' in m for m in doc['materials']), 1)
        self.assertGreaterEqual(sum('reflection' in m.get('extensions', {}).get('CHUPA_surface', {})
                                    for m in doc['materials']), 1)
        self.assertGreaterEqual(sum('fog' in m.get('extensions', {}).get('CHUPA_surface', {})
                                    for m in doc['materials']), 1)
        self.assertEqual({n: views[n]['byteLength'] for n in sorted(views)},
                         {'CHUPA_bindings_1': 36, 'CHUPA_lights_1': 128,
                          'CHUPA_planes_1': 289704, 'CHUPA_suns_1': 28, 'CHUPA_zones_1': 960,
                          'CHUPA_programs_1': views['CHUPA_programs_1']['byteLength']})
        binary = geom[20 + json_len + 8:]
        digests = {n: hashlib.sha256(binary[v['byteOffset']:v['byteOffset'] + v['byteLength']]).hexdigest()
                   for n, v in views.items()}
        self.assertEqual(digests['CHUPA_planes_1'],
                         '221cd982b50a8532d9b0a764222b4846727212f1e3a844b222ed16491a362de7')
        self.assertEqual(digests['CHUPA_zones_1'],
                         '038824f88a9e40bafe557c15e5cc622639dc79b259c8a2619bf88451625f1a35')
        self.assertEqual(digests['CHUPA_suns_1'],
                         '631039bf48a72fba00e7e17992a7d1c03066c5b504e229f649578b90bf3864d2')
        self.assertEqual(digests['CHUPA_lights_1'],
                         'aba4e5772e6cf260fcad30b02fc8732efbc74d0c31607755b29311f180755568')
        bv = views['CHUPA_bindings_1']
        self.assertEqual(struct.unpack('<9f', binary[bv['byteOffset']:bv['byteOffset'] + 36]),
                         (1.0, 164.0, 8.0, 2.0, 172.0, 4.0, 3.0, 176.0, 8.0))
        run = subprocess.run([str(self.loader), str(out / 'geometry.glb')],
                             capture_output=True, text=True, timeout=120)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertIn('primitives=184 vertices=17901 indices=50256 textures=96', run.stdout)
        load = subprocess.run([sys.executable, '-S', str(ROOT / 'tools/world_loader.py'),
                               str(out), 'world/bloodgulch.map'], capture_output=True, text=True)
        self.assertEqual(load.returncode, 0, load.stderr)
        self.assertIn('1 collision blocks', load.stdout)
        self.assertEqual(section['objects'], 'world/bloodgulch.map/section/s0/objects')
        self.assertEqual(section['hulls'], 'world/bloodgulch.map/section/s0/hulls')
        obj = json.loads((out / 'objects.json').read_bytes())
        self.assertEqual((obj['version'], obj['spawn'], len(obj['equipment'])), (1, 22, 35))
        self.assertEqual(obj['pickup']['placement'], 4)
        self.assertEqual(obj['pickup']['rounds'], 60)
        self.assertEqual(obj['pickup']['rate'], 15)
        self.assertEqual(obj['projectile']['speed_per_tick'], 10.8000002)
        self.assertEqual(obj['projectile']['range'], 40)
        self.assertEqual(obj['projectile']['damage'], 10)
        self.assertEqual(obj['target']['health'], 75)
        self.assertEqual(obj['target']['shield'], 75)
        loaded = world_loader.load(out, 'world/bloodgulch.map')
        self.assertEqual(len(loaded[section['id']]['starts']), 71)
        self.assertEqual(len(loaded[section['id']]['hulls']), 91)
        self.assertEqual(loaded[section['id']]['objects']['spawn'], 22)
        bad = bytearray((out / 'hulls.bin').read_bytes())
        bad[16 + 91 * 32] ^= 1
        with self.assertRaises(ValueError):
            world_loader.read_hulls(bytes(bad), 'bad')
        hulls = (out / 'hulls.bin').read_bytes()
        magic, version, count, _ = struct.unpack_from('<4sIII', hulls, 0)
        self.assertEqual((magic, version, count), (b'HULL', 1, 91))
        digests = set()
        for i in range(count):
            _, _, _, size, offset, _ = struct.unpack_from('<4I2Q', hulls, 16 + i * 32)
            payload = hulls[offset:offset + size]
            self.assertEqual(payload[:4], b'CBSP')
            digests.add(hashlib.sha256(payload).hexdigest())
        self.assertEqual(len(digests), 90)

    def test_particle_stream_image_mapping(self):
        tags, pixels, structures = media_fixture.fixture()
        out = Path(tempfile.mkdtemp(dir=self.root))
        for name, data in (('tags', tags), ('pixels', pixels), ('structures', structures)):
            (out / name).write_bytes(data)
        result = subprocess.run([str(self.particle_probe), str(out / 'tags'),
                                 str(out / 'pixels'), str(out / 'structures'),
                                 str(media_fixture.BANK_START), str(out / 'particle.glb')],
                                capture_output=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stderr)
        data = (out / 'particle.glb').read_bytes()
        json_len = struct.unpack_from('<I', data, 12)[0]
        doc = json.loads(data[20:20 + json_len])
        binary = data[20 + json_len + 8:]
        views = {v['name']: v for v in doc['bufferViews'] if v.get('name') == 'CHUPA_particles_1'}
        view = views['CHUPA_particles_1']
        self.assertEqual(view['byteLength'], 48)
        row = struct.unpack_from('<12f', binary, view['byteOffset'])
        self.assertEqual(row[10], 0.0)  # bitmap slot 1 mapped to embedded image index 0
        self.assertEqual(len(doc['images']), 1)
        loaded = subprocess.run([str(self.loader), str(out / 'particle.glb')],
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(loaded.returncode, 0, loaded.stderr)
        self.assertIn('primitives=1 vertices=3 indices=3 textures=2', loaded.stdout)


    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map').is_file(),
                         'missing local bloodgulch.map')
    @unittest.skipUnless((ROOT / 'build/chupa-import').is_file(), 'build chupa-import with --with-blood')
    def test_local_live_export(self):
        import_path = ROOT / 'build/chupa-import'
        if b'chupa_blood_halo_emit_bank' not in subprocess.check_output(['nm', '-gU', str(import_path)]):
            self.skipTest('chupa-import is the fallback build')
        source_map = ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map'
        converted = Path(tempfile.mkdtemp(dir=self.root)) / 'live-converted'
        converted.mkdir()
        subprocess.run([str(import_path), str(converted), str(source_map)],
                       cwd=ROOT, check=True, capture_output=True, timeout=60)
        level = converted / 'bloodgulch'
        index = (level / 'index').read_bytes()
        sizes = struct.unpack_from('<4I', index, 76)
        bank_start = 2048 + sizes[0] + sizes[1]
        live = self.root / 'live.glb'
        result = subprocess.run([str(self.live_probe), str(level / 'tags'),
                                 str(level / 'pixels'), str(level / 'structures'),
                                 str(bank_start), str(live)],
                                capture_output=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stderr)
        data = live.read_bytes()
        json_len = struct.unpack_from('<I', data, 12)[0]
        doc = json.loads(data[20:20 + json_len])
        binary = data[20 + json_len + 8:]
        self.assertEqual(len(doc['skins']), 1)
        self.assertEqual(len(doc['skins'][0]['joints']), 34)
        self.assertEqual([len(m['primitives']) for m in doc['meshes']], [268, 192])
        first_skin = doc['meshes'][1]['primitives'][0]
        self.assertIn('JOINTS_0', first_skin['attributes'])
        self.assertIn('WEIGHTS_0', first_skin['attributes'])
        self.assertNotIn('JOINTS_0', doc['meshes'][0]['primitives'][0]['attributes'])
        views = {v['name']: v for v in doc['bufferViews'] if v.get('name', '').startswith('CHUPA_')}
        rigs_view = views['CHUPA_rigs_1']
        rigs = list(struct.iter_unpack('<3f', binary[rigs_view['byteOffset']:
                                                   rigs_view['byteOffset'] + rigs_view['byteLength']]))
        self.assertEqual(rigs, [(611.0, 0.0, 18.0), (742.0, 18.0, 11.0), (838.0, 29.0, 5.0)])
        bind_view = views['CHUPA_bindings_1']
        bindings = list(struct.iter_unpack('<3f', binary[bind_view['byteOffset']:
                                                         bind_view['byteOffset'] + bind_view['byteLength']]))
        self.assertEqual(len(bindings), 114)
        end = 0
        definitions = set()
        for definition, first, count in bindings:
            self.assertGreaterEqual(first, end)
            self.assertGreaterEqual(count, 1)
            end = first + count
            definitions.add(int(definition))
        self.assertEqual(end, 460)
        self.assertEqual(bindings[0][1], 84)
        self.assertTrue({611, 742, 838}.issubset(definitions))
        loaded = subprocess.run([str(self.loader), str(live)], capture_output=True, text=True, timeout=120)
        self.assertEqual(loaded.returncode, 0, loaded.stderr)
        self.assertIn('instances=460 primitives=460', loaded.stdout)
        self.assertIn('joints=34', loaded.stdout)

    def test_malformed_environment_and_spawns(self):
        tags, pixels, structures = media_fixture.fixture()

        def reject(tag_bytes, structure_bytes):
            out = Path(tempfile.mkdtemp(dir=self.root))
            for name, data in (('tags', tag_bytes), ('pixels', pixels), ('structures', structure_bytes)):
                (out / name).write_bytes(data)
            return subprocess.run([str(self.probe), str(out / 'tags'), str(out / 'pixels'),
                                   str(out / 'structures'), str(media_fixture.BANK_START),
                                   'demo.map', str(out)], capture_output=True, timeout=60)

        bad = bytearray(structures)
        media_fixture.put32(bad, 24 + 180, 0)
        self.assertNotEqual(reject(tags, bytes(bad)).returncode, 0)
        bad = bytearray(tags)
        media_fixture.put32(bad, 1100 + 852, 1)
        media_fixture.put32(bad, 1100 + 856, 0)
        self.assertNotEqual(reject(bytes(bad), structures).returncode, 0)

if __name__ == '__main__':
    unittest.main()
