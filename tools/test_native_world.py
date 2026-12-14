"""Run after ninja native_world. The real-map check uses local converted files only."""
import hashlib
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

if __package__:
    from . import halo_collision, world_catalog
    from .test_halo_collision import triangle
else:
    import halo_collision
    import world_catalog
    from test_halo_collision import triangle

BINARY = Path(os.environ.get('CHUPA_WORLD', 'build/native_world/chupa-world')).resolve()


@unittest.skipUnless(BINARY.is_file(), 'build with ninja native_world')
class NativeWorldTest(unittest.TestCase):
    def probe(self, root, world, point, expected=0):
        run = subprocess.run([BINARY, '.', world, *map(str, point)], cwd=root, capture_output=True,
                             text=True, timeout=15, check=False)
        self.assertEqual(run.returncode, expected, run.stderr)
        return run.stdout

    def test_bounds(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            blocks = halo_collision.export(triangle(0x10000), root, 'bounds')
            world_catalog.publish(root, [{'map': 'bounds', 'path': 'floor', 'collision': blocks}])
            world = 'world/bounds'
            point = (0.25, 0.25, 1)
            self.assertIn('ground z=0.000000 surface=0 material=7', self.probe(root, world, point))
            self.probe(root, world, (1, 1, 1), 3)
            self.probe(root, world, (0, 0, -1), 3)
            path = root / blocks[0]['file']
            data = path.read_bytes()
            path.write_bytes(data[:-1] + b'x')
            self.probe(root, world, point, 1)
            catalog = root / 'catalog.json'
            doc = json.loads(catalog.read_bytes())
            resource, = doc['assets'].values()
            for bad in (data[:-1], data[:8] + b'\xff'*4 + data[12:]):
                path.write_bytes(bad)
                resource.update(size=len(bad), sha256=hashlib.sha256(bad).hexdigest())
                catalog.write_text(json.dumps(doc))
                self.probe(root, world, point, 1)

    @unittest.skipUnless(os.environ.get('CHUPA_BLOODGULCH'), 'set CHUPA_BLOODGULCH to converted directory')
    def test_bloodgulch(self):
        root = Path(os.environ['CHUPA_BLOODGULCH'])
        for point, height in [((96, -150, 3), 0.065796), ((44, -86, 3), 0.008779),
                              ((68, -118, 5), 0.150265)]:
            output = self.probe(root, 'world/bloodgulch.map', point)
            self.assertIn('/geometry:', output)
            self.assertIn('/spawns: 1988 bytes', output)
            self.assertAlmostEqual(float(output.split('ray z=')[1].split()[0]), height, places=4)
            self.assertLess(int(output.split('candidates=')[1].split()[0]), 4916)
            self.assertAlmostEqual(float(output.split('ground z=')[1].split()[0]), height, places=4)
        self.probe(root, 'world/bloodgulch.map', (0, 0, 0), 3)
