"""Compile the existing C catalog tests against the Blood catalog adapters."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/source/libchupa_shell_blood.a'

STUB = '''#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool chupa_host_stage_bank(uint64_t token, uint32_t slot, uint32_t start,
                           uint32_t size, unsigned char *digest, size_t bytes)
{
    (void)token; (void)slot; (void)start; (void)size; (void)digest; (void)bytes;
    return false;
}
bool chupa_host_assets_media_read(uint64_t token, uint64_t offset,
                                  unsigned char *out, size_t bytes)
{
    (void)token; (void)offset; (void)out; (void)bytes;
    return false;
}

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


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
class BloodHaloCatalogTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cc = shutil.which('cc')
        if not cls.cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)
        (cls.root / 'stub.c').write_text(STUB)

    def compile_and_run(self, macro, source, test, extra=()):
        binary = self.root / (Path(test).stem + '-' + macro)
        cmd = [self.cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
               f'-D{macro}', '-I.', '-Isource', str(source), str(test), *extra,
               str(self.root / 'stub.c'), str(ARCHIVE), '-lm', '-o', str(binary)]
        subprocess.run(cmd, cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=30)

    def test_bsp_catalog(self):
        self.compile_and_run('CHUPA_BLOOD_BSP', 'port/linux/game/chupa/bsp_catalog.c',
                             'tools/tests/bsp_catalog_test.c', ['source/physics/bsp_query.c'])

    def test_model_catalog(self):
        self.compile_and_run('CHUPA_BLOOD_MODELS', 'port/linux/game/chupa/model_catalog.c',
                             'tools/tests/model_catalog_test.c')

    def test_object_catalog(self):
        self.compile_and_run('CHUPA_BLOOD_OBJECTS', 'port/linux/game/chupa/object_catalog.c',
                             'tools/tests/object_catalog_test.c')
