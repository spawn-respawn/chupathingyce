import hashlib
import os
import tempfile
import unittest
from collections import Counter
from pathlib import Path

if __package__:
    from . import halo_collision, halo_objects
else:
    import halo_collision
    import halo_objects


class ObjectTest(unittest.TestCase):
    def test_reference_identity(self):
        tags = [('scen', 'Room\\Tree', 123)]
        refs = set()
        result = halo_objects.links([{'type': 'scen', 'path': 'room/tree'},
                                     {'tag_index': 0x12340000}], tags, refs)
        self.assertEqual(refs, {'tag/scen/room%2Ftree'})
        ref = {'asset': 'tag/scen/room%2Ftree'}
        self.assertEqual(result, [ref, {'tag': ref}])
        with self.assertRaises(ValueError):
            halo_objects.links({'tag_index': 1}, tags, refs)

    @unittest.skipUnless(os.environ.get('CHUPA_SOURCE_MAP'), 'set CHUPA_SOURCE_MAP to stock Xbox Blood Gulch')
    def test_conversion(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'objects'
            catalog = halo_objects.export(Path(os.environ['CHUPA_SOURCE_MAP']), root)
            entries = catalog['objects']
            self.assertEqual(Counter(v['type'] for v in entries.values()),
                             {'coll': 36, 'bipd': 2, 'scen': 19, 'weap': 15, 'vehi': 3})
            used = set()
            for obj in entries.values():
                for ref in obj['dependencies']:
                    if ref.startswith('tag/coll/'):
                        self.assertIn(ref, entries)
                for node in obj['fields'].get('nodes', []):
                    for hull in node['bsps']:
                        used.add(hull['sha256'])
            self.assertEqual(used, set(catalog['hulls']))
            self.assertEqual(len(used), 90)
            for digest, resource in catalog['hulls'].items():
                data = (root / resource['file']).read_bytes()
                self.assertEqual(hashlib.sha256(data).hexdigest(), digest)
                halo_collision.read(data)
