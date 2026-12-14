import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

if __package__:
    from . import world_catalog, world_loader
else:
    import world_catalog
    import world_loader


class LoaderTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        scene = b'{"asset":{"version":"2.0"}} '
        self.mesh = struct.pack('<4sIII4s', b'glTF', 2, 20 + len(scene), len(scene), b'JSON') + scene
        (self.root / 'demo.glb').write_bytes(self.mesh)
        block = struct.pack('<4sI9Ih', b'CBSP', 1, *([0] * 8), 1, 7)
        (self.root / 'floor.cbsp').write_bytes(block)
        collision = {'file': 'floor.cbsp', 'sha256': hashlib.sha256(block).hexdigest(), 'shaders': [None]}
        entries = [{'map': 'demo.map', 'path': 'a', 'file': 'demo.glb', 'collision': [collision]},
                   {'map': 'demo.map', 'path': 'b'}]
        self.catalog = self.root / 'catalog.json'
        world_catalog.publish(self.root, entries)

    def test_portable(self):
        # The directory contains only the catalog and its two resources.
        sections = world_loader.load(self.root, 'world/demo.map')
        first, second = sections.values()
        self.assertEqual(first['geometry'], self.mesh)
        self.assertEqual(bytes(first['collision'][0]['tables']['materials']), b'\x07\x00')
        self.assertIsNone(second['geometry'])
        run = subprocess.run([sys.executable, '-S', world_loader.__file__, self.root, 'world/demo.map'],
                             cwd=self.root, check=True, capture_output=True, text=True)
        self.assertIn('1 collision blocks', run.stdout)

    def test_corrupt_resource(self):
        (self.root / 'demo.glb').write_bytes(bytes(len(self.mesh)))
        with self.assertRaisesRegex(ValueError, 'checksum'):
            world_loader.load(self.root, 'world/demo.map')

    def test_broken_bindings(self):
        original = self.catalog.read_bytes()
        for field, value in [('kind', 'glb'), ('shaders', []), ('file', '../floor.cbsp')]:
            catalog = json.loads(original)
            catalog['assets']['world/demo.map/section/a/collision/0'][field] = value
            self.catalog.write_text(json.dumps(catalog))
            with self.assertRaises(ValueError):
                world_loader.load(self.root, 'world/demo.map')
