import hashlib
import tempfile
import unittest
from pathlib import Path

if __package__:
    from . import world_catalog
else:
    import world_catalog


class CatalogTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / 'mesh.glb').write_bytes(b'mesh')
        self.entry = {'map': 'Demo.map', 'path': 'Room\\Floor', 'file': 'mesh.glb'}

    def test_identity_and_order(self):
        empty = {'map': 'Demo.map', 'path': 'empty'}
        a = world_catalog.build(self.root, [self.entry, empty])
        sections = a['worlds']['world/demo.map']
        self.assertIsNone(sections[1]['geometry'])
        self.assertEqual(sections[0]['id'], 'world/demo.map/section/room%2Ffloor')
        (self.root / 'new.glb').write_bytes(b'updated')
        renamed = dict(self.entry, path='room/floor', file='new.glb')
        b = world_catalog.build(self.root, [empty, renamed])
        self.assertEqual(a['assets'].keys(), b['assets'].keys())
        self.assertNotEqual(a['assets'], b['assets'])
        with self.assertRaisesRegex(ValueError, 'duplicate'):
            world_catalog.build(self.root, [self.entry, renamed])

    def test_collision_only(self):
        (self.root / 'test.cbsp').write_bytes(b'solid')
        block = {'file': 'test.cbsp', 'sha256': hashlib.sha256(b'solid').hexdigest(), 'shaders': [None]}
        entry = {'map': 'Demo.map', 'path': 'room', 'collision': [block]}
        data = world_catalog.build(self.root, [entry])
        ref, = data['worlds']['world/demo.map'][0]['collision']
        self.assertEqual(data['assets'][ref]['shaders'], [None])
        (self.root / 'test.cbsp').write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'checksum'):
            world_catalog.publish(self.root, [entry])
        self.assertFalse((self.root / 'catalog.json').exists())

    def test_reject_external_files(self):
        (self.root / 'link.glb').symlink_to(self.root / 'mesh.glb')
        for name in ['../mesh.glb', 'link.glb', 'missing.glb', 'demo.map']:
            with self.assertRaises(ValueError):
                world_catalog.build(self.root, [dict(self.entry, file=name)])
