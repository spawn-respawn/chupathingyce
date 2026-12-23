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
            'games/halo/assets/media/media_catalog.c', str(cls.root / 'stub.c'),
        ]
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I.', '-Iengine', '-Iport/third_party/stb', *sources,
                        str(ARCHIVE), '-lm', '-o', str(cls.loader)],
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
        self.assertEqual(world['collision'], [])
        geom = out / 'geometry.glb'
        asset = catalog['assets'][world['geometry']]
        data = geom.read_bytes()
        self.assertEqual(asset['size'], len(data))
        self.assertEqual(asset['sha256'], hashlib.sha256(data).hexdigest())
        result = subprocess.run([sys.executable, '-S', str(ROOT / 'tools/world_loader.py'),
                                 str(out), 'world/demo.map'], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('0 collision blocks', result.stdout)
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
        geom = (out / 'geometry.glb').read_bytes()
        json_len = struct.unpack_from('<I', geom, 12)[0]
        doc = json.loads(geom[20:20 + json_len])
        self.assertEqual(len(doc['meshes'][0]['primitives']), 159)
        self.assertEqual(len(doc['images']), 41)
        run = subprocess.run([str(self.loader), str(out / 'geometry.glb')],
                             capture_output=True, text=True, timeout=120)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertIn('primitives=159 vertices=12817 indices=35475', run.stdout)
        load = subprocess.run([sys.executable, '-S', str(ROOT / 'tools/world_loader.py'),
                               str(out), 'world/bloodgulch.map'], capture_output=True, text=True)
        self.assertEqual(load.returncode, 0, load.stderr)
        self.assertIn('1 collision blocks', load.stdout)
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

if __name__ == '__main__':
    unittest.main()
