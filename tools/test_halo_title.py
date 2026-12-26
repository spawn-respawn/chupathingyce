"""Validate title conversion without distributing a UI map or reference frames."""
import os
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

try:
    from PIL import Image

    from tools.halo_frontend import menu_art
    from tools.halo_maps import Cache
    from tools.halo_title import duration
except ModuleNotFoundError as exc:
    if exc.name not in ('defusedxml', 'PIL', 'numpy', 'reclaimer'):
        raise
    raise unittest.SkipTest('install tools/requirements-halo-glb.txt') from exc


class TitleTests(unittest.TestCase):
    def test_desktop_widgets(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            menu_art(root)
            data = (root/'title.bin').read_bytes()
            self.assertEqual(struct.unpack_from('<4H', data), (0, 28, 640, 256))
            self.assertEqual(list(struct.iter_unpack('<5H', data[8:])), [
                (194, 247, 256, 33, 0), (192, 283, 256, 33, 1), (192, 319, 256, 33, 2),
                (192, 355, 256, 33, 3), (192, 391, 256, 33, 4)])
            with Image.open(root/'buttons.png') as atlas:
                self.assertEqual(atlas.size, (2048, 1280))
                for row in range(5):
                    off = atlas.crop((0, row*256, 1024, row*256+132))
                    on = atlas.crop((1024, row*256, 2048, row*256+132))
                    self.assertIsNotNone(off.getbbox())
                    self.assertNotEqual(off.tobytes(), on.tobytes())

    @unittest.skipUnless(os.environ.get('CHUPA_UI_MAP'), 'set CHUPA_UI_MAP for Xbox UI script')
    def test_ring_script(self):
        self.assertEqual(duration(Cache(Path(os.environ['CHUPA_UI_MAP']).read_bytes())), 73333)

    @unittest.skipUnless(os.environ.get('CHUPA_TEST_TITLE'), 'set CHUPA_TEST_TITLE to the converted folder')
    def test_native_title(self):
        root = Path(os.environ['CHUPA_TEST_TITLE']).resolve()
        with tempfile.TemporaryDirectory() as folder:
            temp = Path(folder)
            env = dict(os.environ, SDL_AUDIO_DRIVER='dummy', HALO_SAVE_ROOT=folder,
                       CHUPA_MENU_CAPTURE=str(temp/'title.bmp'), CHUPA_QUIT_CAPTURE=str(temp/'quit.bmp'))
            app = Path('build/chupa-preview').resolve()
            result = subprocess.run([app, '--smoke', root], cwd=temp, env=env, check=True,
                                    capture_output=True, text=True, timeout=60)
            self.assertIn('frames consumed', result.stdout)
            self.assertIn('Multiplayer > Local Game > Blood Gulch', result.stdout)
            self.assertFalse((temp/'chupa-viewer.toml').exists())
            for name in ('title', 'quit'):
                with Image.open(temp/f'{name}.bmp') as frame:
                    self.assertIsNotNone(frame.convert('RGB').getbbox())
            # A malformed timeline must fail before rendering or indexing frames.
            frontend = temp/'frontend'
            (frontend/'ring').mkdir(parents=True)
            (frontend/'title.bin').write_bytes((root/'frontend/title.bin').read_bytes())
            (frontend/'ring/times.bin').write_bytes(struct.pack('<5I', 100, 100, 2, 0, 0))
            bad = subprocess.run([app, '--smoke', temp], check=False, cwd=temp, env=env, capture_output=True,
                                 text=True, timeout=15)
            self.assertEqual(bad.returncode, 1)
            self.assertIn('Rebuild frontend/title.bin', bad.stderr)
