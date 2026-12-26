"""Offline integrity and budget tests; opt into captured views and live simulation locally."""
import hashlib
import json
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

try:
    from tools import visual_parity as parity
except ModuleNotFoundError as error:
    if error.name not in ('numpy', 'PIL'):
        raise
    raise unittest.SkipTest('visual tests require NumPy and Pillow') from error


class VisualTests(unittest.TestCase):
    def test_manifest(self):
        with tempfile.TemporaryDirectory() as root:
            maps = Path(root)/'source'
            maps.mkdir()
            entries = {}
            for name in ('ui.map', 'bloodgulch.map'):
                (maps/name).write_bytes(name.encode())
                entries[name] = {'sha256': hashlib.sha256(name.encode()).hexdigest()}
            manifest = maps.parent/'manifest.json'
            manifest.write_text(json.dumps(entries))
            parity.verify_maps(maps, ['bloodgulch'])
            (maps/'ui.map').write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
                parity.verify_maps(maps, ['bloodgulch'])
            manifest.write_text('{}')
            with self.assertRaisesRegex(ValueError, 'no manifest checksum'):
                parity.verify_maps(maps, ['bloodgulch'])

    def test_budgets(self):
        results = {'view': {'mae': 4.5}}
        parity.check_budgets(results, {'view': 4.5})
        with self.assertRaisesRegex(SystemExit, 'view'):
            parity.check_budgets(results, {'view': 4.49})
        with self.assertRaises(ValueError):
            parity.check_budgets(results, {})

    @unittest.skipUnless(os.getenv('CHUPA_REFERENCE'), 'requires local reference captures')
    @unittest.skipUnless(os.getenv('CHUPA_GLB_VIEWER'), 'requires external GLB viewer')
    def test_views(self):
        with tempfile.TemporaryDirectory() as root:
            budget = 'visual_budgets_vulkan.json' if sys.platform == 'linux' else 'visual_budgets.json'
            parity.compare(SimpleNamespace(reference=Path(os.environ['CHUPA_REFERENCE']),
                levels=Path('build/halo-assets/world-09/levels'), output=Path(root),
                names=['bloodgulch', 'chillout', 'damnation'], viewer=Path(os.environ['CHUPA_GLB_VIEWER']),
                budgets=Path('tools')/budget, max_mae=None))

    @unittest.skipUnless(os.getenv('CHUPA_TEST_LIVE') == '1', 'requires --chupa-live game and local assets')
    def test_live(self):
        maps = Path('build/halo-assets/v3/source').resolve()
        parity.verify_maps(maps, ['bloodgulch'])
        settings = {'CHUPA_LIVE_LEVELS': str(Path('build/p1-live-levels').resolve()),
                    'CHUPA_LIVE_TRACE': '1', 'MTL_DEBUG_LAYER': '1'}
        with tempfile.TemporaryDirectory() as root:
            folder = Path(root)/'live'
            game = parity.Reference(Path('build/macos/chupathingy').resolve(), 'bloodgulch', 'gl',
                                    folder, '960x540', 90, settings, None, None, None)
            game.maps = maps
            with game:
                log = (folder/'out.log').read_text(errors='replace')
                frames = re.findall(r'Chupa live: bloodgulch tick=(\d+) eye=\S+ draws=([1-9]\d*)', log)
                self.assertGreater(len({tick for tick, _ in frames}), 1, log[-2000:])
                self.assertNotIn('Chupa live disabled:', log)
                self.assertRegex(log, r'Chupa live: bloodgulch .* vehicles=[1-9]')
