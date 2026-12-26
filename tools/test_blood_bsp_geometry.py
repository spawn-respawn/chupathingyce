"""Synthetic and malformed checks for the Blood renderable BSP geometry blob."""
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
PROBE = ROOT / 'tools/tests/blood/bsp_geometry_pipeline.c'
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
uint64_t chupa_host_glb_alloc(uint64_t n){(void)n;return 0;}
uint64_t chupa_host_glb_realloc(uint64_t p, uint64_t n){(void)p;(void)n;return 0;}
void chupa_host_glb_free(uint64_t p){(void)p;}
uint64_t chupa_host_glb_stb_decode(const unsigned char *b, size_t n, uint64_t l, uint64_t *m, size_t ml)
{(void)b;(void)n;(void)l;(void)m;(void)ml;return 0;}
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
bool chupa_host_media_asset_read(uint64_t s, uint64_t o, uint64_t d, uint64_t b)
{(void)s;(void)o;(void)d;(void)b;return false;}
int32_t chupa_host_surface_read_polygon(uint64_t cb, uint64_t ctx, uint32_t i, void *o, size_t n)
{(void)cb;(void)ctx;(void)i;(void)o;(void)n;return -1;}
bool chupa_host_surface_segment_clear(uint64_t cb, uint64_t ctx, float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{(void)cb;(void)ctx;(void)ax;(void)ay;(void)az;(void)ap;(void)bx;(void)by;(void)bz;(void)bp;return false;}
bool chupa_host_surface_jobs_clear(uint64_t cb, uint64_t ctx, uint32_t c, uint64_t t, float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{(void)cb;(void)ctx;(void)c;(void)t;(void)ax;(void)ay;(void)az;(void)ap;(void)bx;(void)by;(void)bz;(void)bp;return false;}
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
    # tags: shader, bitmap, scenario, psbs
    tags = bytearray(2800)
    put32(tags, 0, BASE + 36)
    put32(tags, 12, 4)
    tags[32:36] = b'sgat'
    classes = [(0, b'osos'), (1, b'mtib'), (2, b'rncs'), (3, b'psbs')]
    for index, kind in classes:
        entry = 36 + 32 * index
        tags[entry:entry + 4] = kind
    shader = 36 + 0 * 32
    put32(tags, shader + 12, 0)
    bitmap = 36 + 1 * 32
    bitmap_group = 900
    put32(tags, bitmap + 20, BASE + bitmap_group)
    put32(tags, bitmap_group + 96, 1)
    put32(tags, bitmap_group + 100, BASE + 1020)
    scenario = 36 + 2 * 32
    scenario_struct = 1100
    refs = 1200
    put32(tags, scenario + 20, BASE + scenario_struct)
    put32(tags, scenario_struct + 1444, 1)
    put32(tags, scenario_struct + 1448, BASE + refs)
    put32(tags, refs + 0, BANK_START)
    put32(tags, refs + 4, 1400)
    put32(tags, refs + 8, MAGIC)
    put32(tags, refs + 28, 3)

    structures = bytearray(1400)
    put32(structures, 0, MAGIC + 24)
    structures[20:24] = b'psbs'
    root = 24
    put32(structures, root + 12, 1)  # lightmap bitmap slot
    put32(structures, root + 248, 1)
    put32(structures, root + 252, MAGIC + 800)
    put32(structures, root + 260, 1)
    put32(structures, root + 264, MAGIC + 820)
    # group: lightmap image 0, one primitive at 860
    put16(structures, 820 + 0, 0)
    put32(structures, 820 + 20, 1)
    put32(structures, 820 + 24, MAGIC + 860)
    # surfaces triangle 0,1,2
    struct.pack_into('<3H', structures, 800, 0, 1, 2)
    m = 860
    put32(structures, m + 12, 0)  # shader slot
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
        struct.pack_into('<Ihh', structures, 1280 + i * 8,
                         0, y * 32767, x * 32767)
    return bytearray(tags), bytearray(structures)


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
class BloodBspGeometryTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        root = Path(cls.tmp.name)
        (root / 'stub.c').write_text(STUB)
        cls.probe = root / 'probe'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-Iengine', str(PROBE), str(root / 'stub.c'), str(ARCHIVE),
                        '-lm', '-o', str(cls.probe)], cwd=ROOT, check=True, timeout=60)

    def run_probe(self, tags, structures):
        tags_path = Path(self.tmp.name) / 'tags'
        struct_path = Path(self.tmp.name) / 'structures'
        out = Path(self.tmp.name) / 'geometry'
        tags_path.write_bytes(tags)
        struct_path.write_bytes(structures)
        out.unlink(missing_ok=True)
        result = subprocess.run([str(self.probe), str(tags_path), str(struct_path),
                                 str(BANK_START), str(out)], capture_output=True, timeout=20)
        return result, (out.read_bytes() if out.exists() else None)

    def test_synthetic_geometry_and_limits(self):
        tags, structures = fixture()
        result, data = self.run_probe(tags, structures)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIsNotNone(data)
        assert data is not None
        self.assertEqual(len(data), 284)
        self.assertEqual(data[:4], b'CGEO')
        self.assertEqual(struct.unpack_from('<II', data, 4), (1, 1))
        self.assertEqual(struct.unpack_from('<6I', data, 16), (3, 1, 3, 3, 1, 0))
        self.assertEqual(struct.unpack_from('<4Q', data, 16 + 24), (72, 104, 272, 0))
        prim = struct.unpack_from('<8I', data, 72)
        self.assertEqual(prim[:5], (0, 1, 0, 0, 3))
        self.assertEqual(prim[5:7], (0, 3))
        self.assertEqual(struct.unpack_from('<3I', data, 272), (0, 2, 1))
        verts = [struct.unpack_from('<14f', data, 104 + i * 56) for i in range(3)]
        self.assertEqual(verts[0][:3], (0.0, 0.0, 0.0))
        self.assertAlmostEqual(verts[1][2], -3.048, places=5)
        self.assertAlmostEqual(verts[2][0], 3.048, places=5)
        self.assertEqual([v[3:6] for v in verts], [(0.0, 1.0, 0.0)] * 3)
        self.assertEqual([v[6:8] for v in verts], [(0.0, 0.0), (0.0, 1.0), (1.0, 0.0)])
        self.assertEqual([v[8:10] for v in verts], [(0.0, 0.0), (1.0, 0.0), (0.0, 1.0)])
        for v in verts:
            self.assertEqual(v[10:14], (0.0, 0.0, 0.0, 0.0))

    def test_malformed_rejected(self):
        cases = []
        def mutate_tags(fn):
            tags, structures = fixture()
            fn(tags)
            cases.append((bytes(tags), structures))

        def mutate_sections(fn):
            tags, structures = fixture()
            fn(structures)
            cases.append((tags, bytes(structures)))
        mutate_tags(lambda t: t.__setitem__(slice(36, 40), b'xxxx'))
        mutate_sections(lambda s: put32(s, 0, 0))
        mutate_sections(lambda s: put32(s, 860 + 192, MAGIC + 1399))
        mutate_sections(lambda s: put16(s, 800, 3))
        mutate_sections(lambda s: put32(s, 1160 + 0, 0x7fc00000))
        mutate_sections(lambda s: s.__setitem__(slice(1160 + 12, 1160 + 16), b'\0\0\0\0'))
        mutate_sections(lambda s: put32(s, 24 + 12, 99))
        for index, (tags, structures) in enumerate(cases):
            with self.subTest(case=index):
                result, data = self.run_probe(tags, structures)
                self.assertNotEqual(result.returncode, 0)
                self.assertIsNone(data)

if __name__ == '__main__':
    unittest.main()
