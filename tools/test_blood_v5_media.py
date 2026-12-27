"""Differential v5 catalog and texture conversion checks against C and Python."""
import contextlib
import os
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
ARCHIVE = BUILD / 'engine' / 'libchupa_shell_blood.a'
IMPORT = BUILD / 'chupa-import'
BASE = 0x803A6000
BANK_BASE = 2048
TAG = 4


def put_u32(data, at, value):
    struct.pack_into('<I', data, at, value & 0xffffffff)


def put_u16(data, at, value):
    struct.pack_into('<H', data, at, value & 0xffff)


def format_stride(fmt):
    return {0: 1, 1: 1, 2: 1, 3: 2, 6: 2, 8: 2, 9: 2, 10: 4, 11: 4, 17: 1}.get(fmt, 0)


def bitmap_bytes(width, height, fmt):
    if fmt in (14, 15, 16):
        return ((width + 3) // 4) * ((height + 3) // 4) * (8 if fmt == 14 else 16)
    stride = format_stride(fmt)
    if not stride:
        raise ValueError('unsupported format')
    return width * height * stride


def cap_levels(width, height, fmt, levels):
    if fmt in (14, 15, 16):
        return min(levels, max(1, width // 4, height // 4).bit_length())
    return levels


def payload(width, height, depth, kind, fmt, flags, levels, *, stored_levels=None, seed=1):
    faces = 6 if kind == 2 else 1
    if stored_levels is None:
        stored_levels = cap_levels(width, height, fmt, levels)
    chunks = []
    for face in range(faces):
        for level in range(stored_levels):
            w = max(1, width >> level)
            h = max(1, height >> level)
            length = bitmap_bytes(w, h, fmt)
            chunks.append(bytes(((seed + face * 37 + level * 53 + i * 11) & 255)
                                for i in range(length)))
    return b''.join(chunks)


def image(width, height, *, depth=1, kind=0, fmt=11, flags=0, levels=1,
          data=None, stored_levels=None, seed=1):
    payload_bytes = data if data is not None else payload(
        width, height, depth, kind, fmt, flags, levels, stored_levels=stored_levels, seed=seed)
    return {'width': width, 'height': height, 'depth': depth, 'type': kind,
            'format': fmt, 'flags': flags, 'mipmaps': levels - 1, 'payload': payload_bytes}


def catalog_fixture(images):
    tag_count = TAG + 1
    header = 36 + tag_count * 32
    group_at = header
    items_at = group_at + 108
    tags = bytearray(items_at + len(images) * 48)
    put_u32(tags, 0, BASE + 36)
    put_u32(tags, 12, tag_count)
    tags[32:36] = b'sgat'
    entry = 36 + TAG * 32
    tags[entry:entry + 4] = b'mtib'
    put_u32(tags, entry + 20, BASE + group_at)
    put_u32(tags, group_at + 96, len(images))
    put_u32(tags, group_at + 100, BASE + items_at)
    pixels = bytearray()
    records = []
    for index, item in enumerate(images):
        p = items_at + 48 * index
        tags[p:p + 4] = b'mtib'
        for offset, value in ((4, item['width']), (6, item['height']), (8, item['depth']),
                              (10, item['type']), (12, item['format']),
                              (14, item['flags']), (20, item['mipmaps'])):
            put_u16(tags, p + offset, value)
        length = len(item['payload'])
        put_u32(tags, p + 24, BANK_BASE + len(pixels) if length else 0)
        put_u32(tags, p + 28, length)
        pixels.extend(item['payload'])
        records.append((TAG, index))
    return bytes(tags), bytes(pixels), records


def reference_ktx2(item, bc1=False):
    rec = bytearray(48)
    rec[:4] = b'mtib'
    struct.pack_into('<6H', rec, 4, item['width'], item['height'], item['depth'],
                     item['type'], item['format'], item['flags'])
    struct.pack_into('<H', rec, 20, item['mipmaps'])
    struct.pack_into('<II', rec, 24, 48, len(item['payload']))
    from types import SimpleNamespace
    try:
        from tools import halo_visuals
    except ModuleNotFoundError:
        import halo_visuals
    return halo_visuals.Visuals(SimpleNamespace(data=bytes(rec) + item['payload'])).ktx2(0, bc1=bc1)


def python_reference_available():
    try:
        import numpy
        import PIL
        import reclaimer

        from tools import halo_visuals
        return bool(PIL and numpy and reclaimer and halo_visuals)
    except ModuleNotFoundError:
        return False


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
class BloodV5MediaTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        root = Path(cls.tmp.name)
        cls.probe = root / 'v5-media-pipeline'
        objs = []

        def compile_source(source, macro='', extra=()):
            obj = root / (Path(source).stem + ('_blood' if 'BLOOD' in macro else '_ref') + '.o')
            cmd = [cc, '-std=gnu11', '-O2', '-I.', '-Iengine', '-Wall', '-Wextra', '-Werror',
                   *extra]
            if macro:
                cmd.append(macro)
            cmd += ['-c', source, '-o', str(obj)]
            subprocess.run(cmd, cwd=ROOT, check=True, timeout=60)
            objs.append(obj)
            return obj

        compile_source('tools/tests/blood/v5_media_pipeline.c')
        compile_source('games/halo/assets/media/v5/bitmap_catalog.c', '-DCHUPA_BLOOD_BITMAPS')
        compile_source('games/halo/assets/media/v5/bitmap_catalog.c',
                       '-Dbitmap_catalog_open=reference_bitmap_catalog_open')
        compile_source('games/halo/assets/media/v5/blood_texture.c', '-DCHUPA_BLOOD_BITMAPS')
        for source in ('games/halo/assets/media/media_catalog.c',
                       'games/halo/assets/media/modern_media.c',
                       'engine/assets/media.c', 'engine/assets/asset_source.c'):
            compile_source(source)
        subprocess.run([cc, '-o', str(cls.probe), *map(str, objs), str(ARCHIVE), '-lm'],
                       cwd=ROOT, check=True, timeout=60)
        cls.python_ref = python_reference_available()

    def run_probe(self, *args):
        return subprocess.run([str(self.probe), *map(str, args)], cwd=ROOT,
                              capture_output=True, text=True, timeout=20)

    def write_fixture(self, tags, pixels):
        path = Path(tempfile.mkdtemp(dir=self.tmp.name))
        (path / 'tags').write_bytes(tags)
        (path / 'pixels').write_bytes(pixels)
        return path / 'tags', path / 'pixels'

    def check_ktx2_item(self, item, expected=None):
        tags, pixels, _ = catalog_fixture([item])
        tags_path, pixels_path = self.write_fixture(tags, pixels)
        out = Path(self.tmp.name) / 'out.ktx2'
        out.unlink(missing_ok=True)
        result = self.run_probe('ktx2', tags_path, pixels_path, TAG, 0, out)
        if expected is None and self.python_ref:
            try:
                expected = reference_ktx2(item)
            except Exception:
                expected = None
        if expected is not None:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(out.exists())
            self.assertEqual(out.read_bytes(), expected)
        elif expected is None and self.python_ref:
            self.assertNotEqual(result.returncode, 0, 'Blood accepted invalid KTX2 shape')
            self.assertFalse(out.exists())
        else:
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_catalog_matches_reference(self):
        items = [
            image(4, 4, fmt=11, seed=1),
            image(8, 4, fmt=14, levels=2, seed=2),
            image(4, 4, kind=2, fmt=11, levels=2, seed=3),
            image(5, 3, fmt=17, seed=4),
        ]
        tags, pixels, _ = catalog_fixture(items)
        tags_path, pixels_path = self.write_fixture(tags, pixels)
        result = self.run_probe('catalog', tags_path, pixels_path)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn('catalog invalid', result.stderr)

    def test_catalog_malformed_matches_reference(self):
        tags, pixels, _ = catalog_fixture([image(4, 4, fmt=11, seed=7)])
        group = 36 + (TAG + 1) * 32
        items = group + 108
        mutations = [
            ('short header', lambda t, p: (t[:35], p)),
            ('bad sgat', lambda t, p: (t[:32] + b'xgat' + t[36:], p)),
            ('first before header', lambda t, p: (t[:0] + struct.pack('<I', 35) + t[4:], p)),
            ('too many tags', lambda t, p: (t[:12] + struct.pack('<I', 999) + t[16:], p)),
            ('bad group pointer', lambda t, p: (t[:36 + TAG * 32 + 20] +
                struct.pack('<I', BASE - 1) + t[36 + TAG * 32 + 24:], p)),
            ('bad items pointer', lambda t, p: (t[:group + 100] +
                struct.pack('<I', BASE - 1) + t[group + 104:], p)),
            ('bad image class', lambda t, p: (t[:items] + b'xxxx' + t[items + 4:], p)),
            ('zero width', lambda t, p: (t[:items + 4] + b'\0\0' + t[items + 6:], p)),
            ('zero height', lambda t, p: (t[:items + 6] + b'\0\0' + t[items + 8:], p)),
            ('zero depth', lambda t, p: (t[:items + 8] + b'\0\0' + t[items + 10:], p)),
            ('bad stored offset', lambda t, p: (t[:items + 24] +
                struct.pack('<I', BANK_BASE + 1) + t[items + 28:], p)),
            ('oversized payload', lambda t, p: (t[:items + 28] +
                struct.pack('<I', len(p) + 1) + t[items + 32:], p)),
            ('group too large', lambda t, p: (t[:group + 96] +
                struct.pack('<I', 65536) + t[group + 100:], p)),
            ('trailing pixels', lambda t, p: (t, p + b'x')),
        ]
        for name, mutate in mutations:
            with self.subTest(case=name):
                damaged_tags, damaged_pixels = mutate(bytearray(tags), bytearray(pixels))
                tags_path, pixels_path = self.write_fixture(bytes(damaged_tags),
                                                            bytes(damaged_pixels))
                result = self.run_probe('catalog', tags_path, pixels_path)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn('catalog invalid', result.stderr)

    def test_texture_formats_and_layouts_match_python(self):
        if not self.python_ref:
            self.skipTest('install tools/requirements-halo-glb.txt for Python parity')
        items = []
        for fmt in (0, 1, 2, 3, 6, 8, 9, 10, 11, 17):
            items.append(image(5, 3, fmt=fmt, seed=fmt + 10))
        for fmt in (0, 6, 9, 10, 11, 17):
            items.append(image(4, 4, fmt=fmt, flags=8, levels=3, seed=fmt + 30))
        for fmt in (14, 15, 16):
            items.append(image(8, 8, fmt=fmt, levels=4, stored_levels=2, seed=fmt + 50))
        items.append(image(9, 7, fmt=14, levels=2, seed=71))
        items.append(image(4, 4, kind=2, fmt=11, levels=2, seed=81))
        items.append(image(8, 8, kind=2, fmt=14, levels=3, stored_levels=2, seed=82))
        for item in items:
            with self.subTest(fmt=item['format'], kind=item['type'], flags=item['flags']):
                self.check_ktx2_item(item)

    def check_bc1_item(self, item, expected=None, reject=False):
        tags, pixels, _ = catalog_fixture([item])
        tags_path, pixels_path = self.write_fixture(tags, pixels)
        out = Path(self.tmp.name) / 'out-bc1.ktx2'
        out.unlink(missing_ok=True)
        result = self.run_probe('bc1', tags_path, pixels_path, TAG, 0, out)
        if reject:
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(out.exists())
            return
        if expected is None and self.python_ref:
            try:
                expected = reference_ktx2(item, bc1=True)
            except Exception:
                expected = None
        if expected is not None:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(out.read_bytes(), expected)
        elif expected is None and self.python_ref:
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(out.exists())
        else:
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_authored_bc1_blocks_preserved(self):
        valid = [
            image(4, 4, fmt=14, levels=1, seed=91),
            image(8, 4, fmt=14, levels=3, stored_levels=2, seed=92),
            image(3, 3, fmt=14, levels=1, seed=93),
        ]
        for item in valid:
            with self.subTest(case='valid', width=item['width'], height=item['height']):
                self.check_bc1_item(item)
        invalid = [
            image(4, 4, fmt=15, data=b'\0' * 16),
            image(4, 4, fmt=14, kind=2, levels=1, data=b'\0' * 48),
            image(4, 4, fmt=14, flags=8, levels=1, data=b'\0' * 8),
            image(8, 8, fmt=14, levels=3, data=b'\0' * 8),
        ]
        for index, item in enumerate(invalid):
            with self.subTest(case='invalid', index=index):
                self.check_bc1_item(item, reject=True)
        if self.python_ref:
            bc = reference_ktx2(valid[1], bc1=True)
            self.assertEqual(struct.unpack_from('<I', bc, 12)[0], 133)
            tags, pixels, _ = catalog_fixture([valid[1]])
            tags_path, pixels_path = self.write_fixture(tags, pixels)
            out = Path(self.tmp.name) / 'checked-bc1.ktx2'
            subprocess.run([str(self.probe), 'bc1', str(tags_path), str(pixels_path), str(TAG),
                            '0', str(out)], cwd=ROOT, check=True, timeout=20)
            self.assertEqual(out.read_bytes(), bc)

    def test_texture_malformed_rejected(self):
        invalid = [
            image(4, 4, fmt=12, data=b'\0' * 64),
            image(4, 4, fmt=11, depth=2, kind=1, data=b'\0' * 128),
            image(4, 2, kind=2, fmt=11, levels=1, data=b'\0' * (4 * 2 * 4 * 6)),
            image(8, 8, fmt=11, levels=3, data=b'\0' * (8 * 8 * 4)),
            image(16385, 1, fmt=11, levels=1, data=b''),
            image(4, 4, fmt=11, levels=65536, data=b''),
            image(3, 3, fmt=11, flags=8, levels=1, data=b'\0' * (3 * 3 * 4)),
            image(4, 4, kind=2, fmt=11, levels=1, data=b'\0' * 65),
        ]
        for index, item in enumerate(invalid):
            with self.subTest(case=index):
                tags, pixels, _ = catalog_fixture([item])
                tags_path, pixels_path = self.write_fixture(tags, pixels)
                out = Path(self.tmp.name) / 'bad.ktx2'
                out.unlink(missing_ok=True)
                result = self.run_probe('ktx2', tags_path, pixels_path, TAG, 0, out)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(out.exists())
                if self.python_ref:
                    with self.assertRaises((ValueError, struct.error, IndexError)):
                        reference_ktx2(item)

    @unittest.skipUnless(IMPORT.is_file(), 'build chupa-import with --with-blood')
    def test_local_halo_maps_match_python_and_catalog(self):
        maps = Path(os.environ.get('CHUPA_TEST_MAPS', ROOT / 'build/all-maps-bc1-test/source'))
        if not maps.is_dir():
            maps = Path(os.environ.get('CHUPA_TEST_MAPS', ''))
        if not maps.is_dir() or not (maps / 'ui.map').is_file():
            self.skipTest('set CHUPA_TEST_MAPS to a directory with local Halo maps')
        symbols = subprocess.check_output(['nm', '-gU', IMPORT])
        if b'chupa_blood_halo_emit_bank' not in symbols:
            self.skipTest('chupa-import is the fallback build')
        converted = Path(self.tmp.name) / 'converted'
        converted.mkdir()
        subprocess.run([IMPORT, str(converted), str(maps / 'ui.map'), str(maps / 'bloodgulch.map')],
                       cwd=ROOT, check=True, capture_output=True, timeout=60)
        chosen = {'ui': [(4, 0), (5, 0), (8, 0)],
                  'bloodgulch': [(4, 0), (6, 0), (8, 0)]}
        bc1_choices = {'ui': [], 'bloodgulch': []}
        reference_cache = {}
        if self.python_ref:
            from tools import halo_maps, halo_visuals
            for name in ('ui', 'bloodgulch'):
                cache = halo_maps.Cache((maps / f'{name}.map').read_bytes())
                reference_cache[name] = (cache, halo_visuals.Visuals(cache))
                seen_formats = {}
                for tag, (kind, _, p) in enumerate(cache.tags):
                    if kind != 'bitm':
                        continue
                    for image_index, rec in enumerate(list(cache.array(p + 96, 48))[:8]):
                        try:
                            payload_bytes = halo_visuals.Visuals(cache).ktx2(rec)
                        except (ValueError, struct.error, IndexError):
                            continue
                        w, h, depth, bitmap_kind, fmt, flags = struct.unpack_from(
                            '<6H', cache.data, rec + 4)
                        if (fmt, bitmap_kind) not in seen_formats and w * h <= 512 * 512:
                            seen_formats[(fmt, bitmap_kind)] = (tag, image_index, payload_bytes)
                        if fmt == 14 and bitmap_kind == 0 and not (flags & 8) and not bc1_choices[name]:
                            with contextlib.suppress(ValueError, struct.error, IndexError):
                                bc1_choices[name].append(
                                    (tag, image_index, halo_visuals.Visuals(cache).ktx2(rec, bc1=True)))
                        if len(seen_formats) >= 10 and bc1_choices[name]:
                            break
                    if len(seen_formats) >= 10:
                        break
                chosen[name] = [(tag, image) for tag, image, _ in seen_formats.values()]
        for name in ('ui', 'bloodgulch'):
            level = converted / name
            with self.subTest(map=name, check='catalog'):
                result = self.run_probe('catalog', level / 'tags', level / 'pixels')
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertNotIn('catalog invalid', result.stderr)
            for tag, image_index in chosen[name]:
                out = Path(self.tmp.name) / f'{name}-{tag}-{image_index}.ktx2'
                result = self.run_probe('ktx2', level / 'tags', level / 'pixels',
                                        tag, image_index, out)
                self.assertEqual(result.returncode, 0, result.stderr)
                if name in reference_cache:
                    cache, visuals = reference_cache[name]
                    _, _, p = cache.tags[tag]
                    rec = list(cache.array(p + 96, 48))[image_index]
                    self.assertEqual(out.read_bytes(), visuals.ktx2(rec))
            for tag, image_index, expected in bc1_choices[name]:
                out = Path(self.tmp.name) / f'{name}-{tag}-{image_index}-bc1.ktx2'
                result = self.run_probe('bc1', level / 'tags', level / 'pixels',
                                        tag, image_index, out)
                self.assertEqual(result.returncode, 0, result.stderr)
                if name in reference_cache:
                    self.assertEqual(out.read_bytes(), expected)
