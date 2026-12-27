"""Compare the Blood-native full offline object-schema catalog with Python."""
import json
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_shell_blood.a'
PROBE = ROOT / 'tools/tests/blood/objects_pipeline.c'
ARCHIVE_HOST = ROOT / 'port/linux/game/content_sha256.c'
sys.path.insert(0, str(ROOT / 'tools'))
import test_blood_bsp_glb as media_fixture  # noqa: E402, I001


def python_reference_available():
    try:
        import numpy  # noqa: F401
        import PIL  # noqa: F401
        import reclaimer  # noqa: F401
        from tools import halo_objects  # noqa: F401
        return True
    except ModuleNotFoundError:
        return False


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
class BloodFullObjectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        root = Path(cls.tmp.name)
        stub = root / 'stub.c'
        stub.write_text(media_fixture.STUB)
        cls.probe = root / 'objects-pipeline'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-DCHUPA_NATIVE_ONLY', '-I.', '-Iengine', '-Iport/linux/game',
                        '-Iengine/serialization', '-DCHUPA_BLOOD_OBJECTS', str(PROBE),
                        'games/halo/assets/media/v5/blood_objects.c', str(ARCHIVE_HOST),
                        str(stub), str(ARCHIVE), '-lm', '-o', str(cls.probe)],
                       cwd=ROOT, check=True, timeout=120)

    @unittest.skipUnless(python_reference_available(),
                         'install tools/requirements-halo-glb.txt for Python reference parity')
    @unittest.skipUnless((ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map').is_file(),
                         'missing local bloodgulch.map')
    @unittest.skipUnless((ROOT / 'build/chupa-import').is_file(), 'build chupa-import with --with-blood')
    def test_local_bloodgulch_matches_python(self):
        import_path = ROOT / 'build/chupa-import'
        if b'chupa_blood_halo_emit_bank' not in subprocess.check_output(['nm', '-gU', str(import_path)]):
            self.skipTest('chupa-import is the fallback build')
        source_map = ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map'
        converted = Path(tempfile.mkdtemp(dir=self.tmp.name)) / 'converted'
        converted.mkdir()
        subprocess.run([str(import_path), str(converted), str(source_map)],
                       cwd=ROOT, check=True, capture_output=True, timeout=60)
        out = Path(tempfile.mkdtemp(dir=self.tmp.name)) / 'objects'
        out.mkdir()
        result = subprocess.run([str(self.probe), str(converted / 'bloodgulch/tags'),
                                 str(source_map), str(out)],
                                capture_output=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr)
        expected = Path(tempfile.mkdtemp(dir=self.tmp.name)) / 'expected'
        from tools import halo_objects
        reference = halo_objects.export(source_map, expected)
        actual = json.loads((out / 'objects.json').read_bytes())
        self.assertEqual(actual, reference)
        self.assertEqual(len(actual['objects']), 75)
        self.assertEqual(len(actual['hulls']), 90)
        for digest, entry in actual['hulls'].items():
            data = (out / entry['file']).read_bytes()
            self.assertEqual(len(data), entry['size'])
            self.assertEqual(__import__('hashlib').sha256(data).hexdigest(), digest)

    def test_malformed_tags_rejected(self):
        source_map = ROOT / 'build/all-maps-bc1-test/source/bloodgulch.map'
        short = Path(tempfile.mkdtemp(dir=self.tmp.name)) / 'tags'
        short.write_bytes(b'\0' * 63)
        out = Path(tempfile.mkdtemp(dir=self.tmp.name))
        result = subprocess.run([str(self.probe), str(short), str(source_map), str(out)],
                                capture_output=True, timeout=30)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse((out / 'objects.json').exists())

if __name__ == '__main__':
    unittest.main()
