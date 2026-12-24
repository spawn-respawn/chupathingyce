"""Synthetic checks for Blood renderable-BSP GLB output and C loader admission."""
import json
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_glb_scene  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_shell_blood.a'
PROBE = ROOT / 'tools/tests/blood/bsp_glb_pipeline.c'
BASE = 0x803A6000
MAGIC = 0x81000000
BANK_START = 2048
STUB = '''#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool chupa_host_stage_bank(uint64_t t, uint32_t s, uint32_t a, uint32_t z,
                           unsigned char *d, size_t n)
{(void)t;(void)s;(void)a;(void)z;(void)d;(void)n;return false;}
bool chupa_host_assets_media_read(uint64_t t, uint64_t o, unsigned char *d, size_t n)
{(void)t;(void)o;(void)d;(void)n;return false;}

bool chupa_host_world_visit(uint64_t t, uint64_t h, uint32_t k, const unsigned char *id, size_t n, uint64_t m)
{(void)t;(void)h;(void)k;(void)id;(void)n;(void)m;return false;}
uint64_t chupa_host_catalog_open(uint64_t t, const unsigned char *n, size_t l, uint64_t m)
{(void)t;(void)n;(void)l;(void)m;return 0;}
uint64_t chupa_host_catalog_size(uint64_t t, uint64_t h){(void)t;(void)h;return 0;}
uint64_t chupa_host_catalog_read(uint64_t t, uint64_t h, uint64_t o, unsigned char *d, size_t n)
{(void)t;(void)h;(void)o;(void)d;(void)n;return 0;}
void chupa_host_catalog_close(uint64_t t, uint64_t h){(void)t;(void)h;}
uint32_t chupa_host_ai_intent_execute(uint64_t a, uint64_t b, uint64_t c, void *d, size_t e)
{(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
uint32_t chupa_host_ai_behavior_tick(uint64_t a, uint64_t b, uint32_t c, uint32_t d)
{(void)a;(void)b;(void)c;(void)d;return 0;}
void chupa_host_ai_behavior_cancel(uint64_t a, uint64_t b, uint32_t c, uint32_t d)
{(void)a;(void)b;(void)c;(void)d;}
bool chupa_host_ai_behavior_relevant(uint64_t a, uint64_t b, uint32_t c)
{(void)a;(void)b;(void)c;return false;}
uint32_t chupa_host_ai_traversal_availability(uint64_t a, uint64_t b, uint32_t c, uint32_t d, uint32_t e)
{(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
uint32_t chupa_host_ai_traversal_reserve(uint64_t a, uint64_t b, uint32_t c, uint32_t d, uint32_t e, uint64_t *f, size_t g)
{(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return 0;}
uint32_t chupa_host_ai_traversal_execute(uint64_t a, uint64_t b, uint32_t c, uint32_t d, uint32_t e, uint64_t f)
{(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
void chupa_host_ai_traversal_release(uint64_t a, uint64_t b, uint32_t c, uint64_t d, uint32_t e)
{(void)a;(void)b;(void)c;(void)d;(void)e;}
bool chupa_host_core_sort_after(uint64_t cb, uint64_t ctx, uint64_t l, uint64_t r)
{(void)cb;(void)ctx;(void)l;(void)r;return false;}
bool chupa_host_memory_hash_inspect(uint64_t cb, uint64_t ctx, uint64_t i, uint64_t *s, size_t n)
{(void)cb;(void)ctx;(void)i;(void)s;(void)n;return false;}
bool chupa_host_physics_bsp2d_read(uint64_t cb, uint64_t ctx, uint64_t i, void *o, size_t n)
{(void)cb;(void)ctx;(void)i;(void)o;(void)n;return false;}
bool chupa_host_assets_read_at_raw(uint64_t cb, uint64_t ctx, uint64_t o, uint64_t d, uint64_t b)
{(void)cb;(void)ctx;(void)o;(void)d;(void)b;return false;}
bool chupa_host_assets_decode_raw(uint64_t cb, uint64_t e, uint64_t eb, uint64_t d, uint64_t db)
{(void)cb;(void)e;(void)eb;(void)d;(void)db;return false;}
bool chupa_host_entities_codec_encode(uint64_t cb, uint64_t w, uint64_t p)
{(void)cb;(void)w;(void)p;return false;}
bool chupa_host_entities_codec_decode(uint64_t cb, uint64_t p, uint64_t w)
{(void)cb;(void)p;(void)w;return false;}
uint64_t chupa_host_state_save(uint64_t cb, uint64_t ctx, uint64_t o, uint64_t c)
{(void)cb;(void)ctx;(void)o;(void)c;return 0;}
bool chupa_host_state_stage(uint64_t cb, uint64_t ctx, uint64_t d, uint64_t b)
{(void)cb;(void)ctx;(void)d;(void)b;return false;}
void chupa_host_state_publish(uint64_t cb, uint64_t ctx){(void)cb;(void)ctx;}
bool chupa_host_state_validate(uint64_t cb, uint64_t ctx){(void)cb;(void)ctx;return false;}
int32_t chupa_host_surface_read_polygon(uint64_t cb, uint64_t ctx, uint32_t i, void *o, size_t n)
{(void)cb;(void)ctx;(void)i;(void)o;(void)n;return -1;}
bool chupa_host_surface_segment_clear(uint64_t cb, uint64_t ctx, float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{(void)cb;(void)ctx;(void)ax;(void)ay;(void)az;(void)ap;(void)bx;(void)by;(void)bz;(void)bp;return false;}
bool chupa_host_surface_jobs_clear(uint64_t cb, uint64_t ctx, uint32_t c, uint64_t t, float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{(void)cb;(void)ctx;(void)c;(void)t;(void)ax;(void)ay;(void)az;(void)ap;(void)bx;(void)by;(void)bz;(void)bp;return false;}
bool chupa_host_media_asset_read(uint64_t s, uint64_t o, uint64_t d, uint64_t b)
{(void)s;(void)o;(void)d;(void)b;return false;}
uint64_t chupa_host_glb_alloc(uint64_t n){(void)n;return 0;}
uint64_t chupa_host_glb_realloc(uint64_t p, uint64_t n){(void)p;(void)n;return 0;}
void chupa_host_glb_free(uint64_t p){(void)p;}
uint64_t chupa_host_glb_stb_decode(const unsigned char *b, size_t n, uint64_t l, uint64_t *m, size_t ml)
{(void)b;(void)n;(void)l;(void)m;(void)ml;return 0;}
bool chupa_host_glb_stb_measure(const unsigned char *b, size_t n, uint64_t l, uint64_t *m, size_t ml)
{(void)b;(void)n;(void)l;(void)m;(void)ml;return false;}
bool chupa_host_glb_stb_decode_into(const unsigned char *b, size_t n, uint64_t w, uint64_t h, uint64_t d)
{(void)b;(void)n;(void)w;(void)h;(void)d;return false;}
void chupa_host_glb_ktx2_release(uint64_t p){(void)p;}
bool chupa_host_glb_ktx2_decode(uint64_t t, uint32_t i, const unsigned char *b, size_t n, uint64_t *m, size_t ml)
{(void)t;(void)i;(void)b;(void)n;(void)m;(void)ml;return false;}
'''


def put32(data, at, value):
    struct.pack_into('<I', data, at, value & 0xffffffff)


def put16(data, at, value):
    struct.pack_into('<H', data, at, value & 0xffff)


def fixture():
    tags = bytearray(4000)
    put32(tags, 0, BASE + 36)
    put32(tags, 12, 4)
    tags[32:36] = b'sgat'
    classes = [(0, b'vnes'), (1, b'mtib'), (2, b'rncs'), (3, b'psbs')]
    for index, kind in classes:
        entry = 36 + 32 * index
        tags[entry:entry + 4] = kind
    shader_root = 3000
    put32(tags, 36 + 20, BASE + shader_root)
    ref = shader_root + 0x88
    tags[ref:ref + 4] = b'mtib'
    put32(tags, ref + 12, 1)
    bitmap_group = 900
    put32(tags, 36 + 32 + 20, BASE + bitmap_group)
    put32(tags, bitmap_group + 96, 1)
    put32(tags, bitmap_group + 100, BASE + 1020)
    image = 1020
    tags[image:image + 4] = b'mtib'
    put16(tags, image + 4, 4)
    put16(tags, image + 6, 4)
    put16(tags, image + 8, 1)
    put16(tags, image + 12, 11)
    put32(tags, image + 24, 2048)
    put32(tags, image + 28, 64)
    pixels = bytes(range(64))
    scenario_struct = 1100
    refs = 1200
    put32(tags, 36 + 2 * 32 + 20, BASE + scenario_struct)
    put32(tags, scenario_struct + 1444, 1)
    put32(tags, scenario_struct + 1448, BASE + refs)
    put32(tags, refs + 0, BANK_START)
    put32(tags, refs + 4, 1800)
    put32(tags, refs + 8, MAGIC)
    put32(tags, refs + 28, 3)

    structures = bytearray(1800)
    put32(structures, 0, MAGIC + 24)
    structures[20:24] = b'psbs'
    root = 24
    put32(structures, root + 12, 1)
    put32(structures, root + 248, 1)
    put32(structures, root + 252, MAGIC + 800)
    put32(structures, root + 260, 1)
    put32(structures, root + 264, MAGIC + 820)
    put16(structures, 820, 0)
    put32(structures, 820 + 20, 1)
    put32(structures, 820 + 24, MAGIC + 860)
    struct.pack_into('<3H', structures, 800, 0, 1, 2)
    m = 860
    put32(structures, m + 12, 0)
    put32(structures, m + 20, 0)
    put32(structures, m + 24, 1)
    put32(structures, m + 180, 3)
    put32(structures, m + 192, MAGIC + 1120)
    put32(structures, m + 200, 3)
    put32(structures, m + 212, MAGIC + 1140)
    put32(structures, 1120 + 4, MAGIC + 1160)
    put32(structures, 1140 + 4, MAGIC + 1280)
    for i, (x, y) in enumerate(((0, 0), (0, 1), (1, 0))):
        struct.pack_into('<3f3I2f', structures, 1160 + i * 32,
                         x, y, 0, 511 << 22, 0, 0, x, y)
        struct.pack_into('<Ihh', structures, 1280 + i * 8, 0,
                         y * 32767, x * 32767)
    # Minimal valid world environment: one plane/node/leaf/cluster, no sky.
    put32(structures, root + 176, 1)
    put32(structures, root + 180, MAGIC + 1320)
    put32(structures, root + 224, 1)
    put32(structures, root + 228, MAGIC + 1480)
    put32(structures, root + 308, 1)
    put32(structures, root + 312, MAGIC + 1560)
    put32(structures, 1320, 1)
    put32(structures, 1324, MAGIC + 1440)
    put32(structures, 1332, 1)
    put32(structures, 1336, MAGIC + 1520)
    struct.pack_into('<i', structures, 1440, 0)
    put32(structures, 1444, 0xffffffff)
    put32(structures, 1448, 0xffffffff)
    put16(structures, 1480 + 8, 0)
    struct.pack_into('<4f', structures, 1520, 0, 0, 1, 0)
    put16(structures, 1560, 0xffff)
    put16(structures, 1562, 0xffff)
    put16(structures, 1568, 0xffff)
    return bytes(tags), pixels, bytes(structures)


def ktx2_cube_fixture():
    """2x2 RGBAS mip chain with six faces and distinct per-face pixels."""
    width = height = 2
    faces = 6
    levels = 2
    level1_bytes = 1 * 1 * 4 * faces
    level0_bytes = width * height * 4 * faces
    data_offset = 80 + 24 * levels + 92
    off1 = data_offset
    off0 = off1 + level1_bytes
    data = bytearray(off0 + level0_bytes)
    data[:12] = b'\xabKTX 20\xbb\r\n\x1a\n'
    put32(data, 12, 37)
    put32(data, 16, 1)
    put32(data, 20, width)
    put32(data, 24, height)
    put32(data, 28, 0)
    put32(data, 32, 0)
    put32(data, 36, faces)
    put32(data, 40, levels)
    put32(data, 44, 0)
    put32(data, 48, 80 + 24 * levels)
    put32(data, 52, 92)
    put32(data, 80, off0)
    put32(data, 84, 0)
    put32(data, 88, level0_bytes)
    put32(data, 92, 0)
    put32(data, 96, level0_bytes)
    put32(data, 100, 0)
    put32(data, 104, off1)
    put32(data, 108, 0)
    put32(data, 112, level1_bytes)
    put32(data, 116, 0)
    put32(data, 120, level1_bytes)
    put32(data, 124, 0)
    dfd = 80 + 24 * levels
    put32(data, dfd, 92)
    put32(data, dfd + 4, 0)
    put16(data, dfd + 8, 2)
    put16(data, dfd + 10, 88)
    data[dfd + 12] = 1
    data[dfd + 13] = 1
    data[dfd + 14] = 1
    data[dfd + 15] = 0
    put32(data, dfd + 16, 0)
    put32(data, dfd + 20, 4)
    put32(data, dfd + 24, 0)
    for face in range(faces):
        for pixel in range(width * height):
            src = off0 + (face * width * height + pixel) * 4
            data[src:src + 4] = bytes((face * 37 + pixel * 11 + c) % 256 for c in range(4))
        src = off1 + face * 4
        data[src:src + 4] = bytes((face * 53 + c * 7 + 3) % 256 for c in range(4))
    return bytes(data)


def glb_with_ktx2(base_path, output_path, ktx2):
    glb = bytearray(base_path.read_bytes())
    json_len = struct.unpack_from('<I', glb, 12)[0]
    doc = json.loads(glb[20:20 + json_len])
    bin_len = struct.unpack_from('<I', glb, 20 + json_len)[0]
    binary = bytearray(glb[20 + json_len + 8:20 + json_len + 8 + bin_len])
    view = doc['bufferViews'][2]
    view['byteOffset'] = len(binary)
    view['byteLength'] = len(ktx2)
    doc['images'][0]['mimeType'] = 'image/ktx2'
    binary.extend(ktx2)
    binary.extend(b'\0' * (-len(binary) % 4))
    doc['buffers'][0]['byteLength'] = len(binary)
    header = json.dumps(doc).encode()
    header += b' ' * (-len(header) % 4)
    chunks = struct.pack('<I4s', len(header), b'JSON') + header + \
        struct.pack('<I4s', len(binary), b'BIN\0') + bytes(binary)
    output_path.write_bytes(struct.pack('<4sII', b'glTF', 2, len(chunks) + 12) + chunks)


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
class BloodBspGlbTest(unittest.TestCase):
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
        cls.probe = cls.root / 'probe'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-Iengine', str(PROBE), str(cls.root / 'stub.c'), str(ARCHIVE),
                        '-lm', '-o', str(cls.probe)], cwd=ROOT, check=True, timeout=60)
        cls.loader = cls.root / 'loader'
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

    def run_probe(self, tags, pixels, structures):
        paths = []
        for name, data in (('tags', tags), ('pixels', pixels), ('structures', structures)):
            path = self.root / name
            path.write_bytes(data)
            paths.append(path)
        out = self.root / 'scene.glb'
        out.unlink(missing_ok=True)
        result = subprocess.run([str(self.probe), *(str(p) for p in paths),
                                 str(BANK_START), str(out)], capture_output=True, timeout=30)
        return result, (out.read_bytes() if out.exists() else None)

    def check_loader(self, data):
        path = self.root / 'loader-input.glb'
        path.write_bytes(data)
        result = subprocess.run([str(self.loader), str(path)],
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout

    def test_synthetic_glb(self):
        result, data = self.run_probe(*fixture())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIsNotNone(data)
        assert data is not None
        magic, version, total = struct.unpack_from('<4sII', data)
        self.assertEqual((magic, version, total), (b'glTF', 2, len(data)))
        json_len, kind = struct.unpack_from('<I4s', data, 12)
        self.assertEqual(kind, b'JSON')
        doc = json.loads(data[20:20 + json_len])
        self.assertEqual(doc['asset']['version'], '2.0')
        self.assertEqual(len(doc['meshes'][0]['primitives']), 1)
        prim = doc['meshes'][0]['primitives'][0]
        self.assertEqual(prim['material'], 0)
        self.assertEqual(set(prim['attributes']), {
            'POSITION', 'NORMAL', 'TEXCOORD_0', 'TEXCOORD_1', '_CHUPA_INCIDENT'})
        self.assertEqual(len(doc['materials']), 1)
        mat = doc['materials'][0]
        self.assertEqual(mat['occlusionTexture'], {'index': 0, 'texCoord': 1})
        self.assertIn('CHUPA_lightmap', doc['extensionsUsed'])
        self.assertIn('CHUPA_lightmap', mat['extensions'])
        self.assertEqual(len(doc['images']), 1)
        self.assertEqual(doc['images'][0]['mimeType'], 'image/ktx2')
        self.assertEqual(len(doc['buffers']), 1)
        bin_offset = 20 + json_len + 8
        bin_len, bin_kind = struct.unpack_from('<I4s', data, 20 + json_len)
        self.assertEqual(bin_kind, b'BIN\0')
        binary = data[bin_offset:bin_offset + bin_len]
        self.assertEqual(binary[sum(doc['bufferViews'][i]['byteLength']
                                    for i in range(6)):][:12],
                         b'\xabKTX 20\xbb\r\n\x1a\n')

        def accessor(index):
            a = doc['accessors'][index]
            v = doc['bufferViews'][a['bufferView']]
            return binary[v['byteOffset']:v['byteOffset'] + v['byteLength']]

        pos = struct.unpack('<9f', accessor(prim['attributes']['POSITION']))
        self.assertEqual(pos[:3], (0.0, 0.0, 0.0))
        self.assertAlmostEqual(pos[5], -3.048, places=5)
        self.assertAlmostEqual(pos[6], 3.048, places=5)
        self.assertEqual(struct.unpack('<3I', accessor(prim['indices'])), (0, 2, 1))
        self.assertEqual(struct.unpack('<6f', accessor(prim['attributes']['TEXCOORD_1'])),
                         (0.0, 0.0, 1.0, 0.0, 0.0, 1.0))
        self.assertIn('primitives=1 vertices=3 indices=3 textures=2', self.check_loader(data))

    @unittest.skipUnless((ROOT / "build/chupa-import").is_file(),
                         'build chupa-import with --with-blood')
    def test_local_bloodgulch_glb(self):
        maps = Path(ROOT / 'build/all-maps-bc1-test/source')
        if not (maps / 'bloodgulch.map').is_file():
            self.skipTest('missing local bloodgulch.map')
        import_path = ROOT / 'build/chupa-import'
        if b'chupa_blood_halo_emit_bank' not in subprocess.check_output(['nm', '-gU', str(import_path)]):
            self.skipTest('chupa-import is the fallback build')
        converted = self.root / 'converted'
        converted.mkdir()
        subprocess.run([str(import_path), str(converted), str(maps / 'bloodgulch.map')],
                       cwd=ROOT, check=True, capture_output=True, timeout=60)
        level = converted / 'bloodgulch'
        index = (level / 'index').read_bytes()
        sizes = struct.unpack_from('<4I', index, 76)
        bank_start = 2048 + sizes[0] + sizes[1]
        path_args = [str(level / 'tags'), str(level / 'pixels'), str(level / 'structures'),
                     str(bank_start), str(self.root / 'bloodgulch.glb')]
        result = subprocess.run([str(self.probe), *path_args], capture_output=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr)
        data = (self.root / 'bloodgulch.glb').read_bytes()
        json_len = struct.unpack_from('<I', data, 12)[0]
        doc = json.loads(data[20:20 + json_len])
        self.assertEqual(len(doc['meshes'][0]['primitives']), 79)
        self.assertEqual(len(doc['accessors']), 79 * 6)
        out = self.check_loader(data)
        self.assertIn('primitives=79 vertices=5790 indices=16509', out)


    def test_native_internal_ktx2_decodes_cube_atlas(self):
        base = self.root / 'base-png.glb'
        test_glb_scene.fixture(base)
        cube = self.root / 'cube.ktx2.glb'
        glb_with_ktx2(base, cube, ktx2_cube_fixture())
        out = self.check_loader(cube.read_bytes())
        self.assertIn('primitives=1 vertices=4 indices=6 textures=2', out)
        bad = bytearray(ktx2_cube_fixture())
        put32(bad, 12, 0)
        broken = self.root / 'broken.ktx2.glb'
        glb_with_ktx2(base, broken, bytes(bad))
        result = subprocess.run([str(self.loader), str(broken)],
                                capture_output=True, text=True, timeout=30)
        self.assertNotEqual(result.returncode, 0)

    def test_synthetic_detail_program_and_malformed_shaders(self):
        tags, pixels, structures = fixture()
        tags = bytearray(tags)
        # Request a detail program on the synthetic senv shader with the same
        # bitmap reused as base, primary, and micro detail map.
        put16(tags, 3000 + 40, 1)  # env alpha_tested
        put32(tags, 3000 + 176, 0)  # double_biased_multiply
        struct.pack_into('<f', tags, 3000 + 180, 1.0)
        tags[3000 + 184:3000 + 188] = b'mtib'
        put32(tags, 3000 + 184 + 12, 1)
        put16(tags, 3000 + 244, 0)
        struct.pack_into('<f', tags, 3000 + 248, 1.0)
        tags[3000 + 252:3000 + 256] = b'mtib'
        put32(tags, 3000 + 252 + 12, 1)
        result, data = self.run_probe(bytes(tags), pixels, structures)
        self.assertEqual(result.returncode, 0, result.stderr)
        assert data is not None
        json_len = struct.unpack_from('<I', data, 12)[0]
        doc = json.loads(data[20:20 + json_len])
        binary = data[20 + json_len + 8:]
        mat = doc['materials'][0]
        self.assertEqual(mat['alphaMode'], 'MASK')
        self.assertEqual(mat['extensions']['CHUPA_surface']['program'], [1])
        self.assertIn('CHUPA_display_space', doc['extensionsUsed'])
        self.assertIn('CHUPA_display_space', doc['extensions'])
        views = {v['name']: v for v in doc['bufferViews'] if v.get('name')}
        program = views['CHUPA_programs_1']
        self.assertEqual(program['byteLength'], 452 * 4)
        floats = struct.unpack_from('<452f', binary, program['byteOffset'])
        self.assertEqual(floats[:4], (4.0, 0.0, 2.0, 1.0))
        # base, primary, micro slots point at embedded images (+1), and the
        # secondary slot is unused.
        self.assertGreater(floats[4], 0.0)
        self.assertEqual(floats[5:8], (1.0, 1.0, 1.0))
        self.assertEqual(floats[28], floats[4])
        self.assertEqual(floats[29:32], (1.0, 1.0, 1.0))
        self.assertEqual(floats[52], 0.0)
        self.assertEqual(floats[76], floats[4])
        self.assertEqual(floats[77:80], (1.0, 1.0, 1.0))
        # A derived baked RGBA8 image exists beside the raw bitmap.
        derived = [i for i, im in enumerate(doc['images'])
                   if struct.unpack_from('<I', binary, doc['bufferViews'][im['bufferView']]['byteOffset'] + 40)[0] == 1]
        self.assertTrue(derived)
        self.assertIn('primitives=1 vertices=3 indices=3', self.check_loader(data))

        # Malformed shader combinations must fail before publishing a GLB.
        bad = bytearray(tags)
        put16(bad, 3000 + 176, 3)  # unknown detail function
        self.assertNotEqual(self.run_probe(bytes(bad), pixels, structures)[0].returncode, 0)
        bad = bytearray(tags)
        put32(bad, 3000 + 180, 0x7fc00000)  # nonfinite detail scale
        self.assertNotEqual(self.run_probe(bytes(bad), pixels, structures)[0].returncode, 0)
        bad = bytearray(tags)
        tags_bad = bytearray(tags)
        tags_bad[3000 + 296:3000 + 300] = b'mtib'
        put32(tags_bad, 3000 + 296 + 12, 9999)
        self.assertNotEqual(self.run_probe(bytes(tags_bad), pixels, structures)[0].returncode, 0)
        bad = bytearray(tags)
        bad[36:40] = b'ihcs'
        put32(bad, 3000 + 84, 5)
        self.assertNotEqual(self.run_probe(bytes(bad), pixels, structures)[0].returncode, 0)

    def test_malformed_rejected(self):
        cases = []
        tags, pixels, structures = fixture()
        bad = bytearray(tags)
        put32(bad, 36 + 2 * 32 + 20, 0)
        cases.append((bytes(bad), pixels, structures))
        bad = bytearray(tags)
        put32(bad, 3000 + 0x88 + 12, 9999)
        cases.append((bytes(bad), pixels, structures))
        cases.append((tags, pixels[:-1], structures))
        bad = bytearray(structures)
        put16(bad, 800, 3)
        cases.append((tags, pixels, bytes(bad)))
        for index, args in enumerate(cases):
            with self.subTest(case=index):
                result, data = self.run_probe(*args)
                self.assertNotEqual(result.returncode, 0)
                self.assertIsNone(data)

if __name__ == '__main__':
    unittest.main()
