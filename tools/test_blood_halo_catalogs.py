"""Compile the existing C catalog tests against the Blood catalog adapters."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_shell_blood.a'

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
uint64_t chupa_host_glb_alloc(uint64_t n){(void)n;return 0;}
uint64_t chupa_host_glb_realloc(uint64_t p, uint64_t n){(void)p;(void)n;return 0;}
void chupa_host_glb_free(uint64_t p){(void)p;}
uint64_t chupa_host_glb_stb_decode(const unsigned char *b, size_t n, uint64_t l, uint64_t *m, size_t ml)
{(void)b;(void)n;(void)l;(void)m;(void)ml;return 0;}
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
               f'-D{macro}', '-I.', '-Iengine', str(source), str(test), *extra,
               str(self.root / 'stub.c'), str(ARCHIVE), '-lm', '-o', str(binary)]
        subprocess.run(cmd, cwd=ROOT, check=True, timeout=60)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=30)

    def test_bsp_catalog(self):
        self.compile_and_run('CHUPA_BLOOD_BSP', 'games/halo_chupa/bsp_catalog.c',
                             'tools/tests/bsp_catalog_test.c', ['engine/physics/bsp_query.c'])

    def test_model_catalog(self):
        self.compile_and_run('CHUPA_BLOOD_MODELS', 'games/halo_chupa/model_catalog.c',
                             'tools/tests/model_catalog_test.c')

    def test_object_catalog(self):
        self.compile_and_run('CHUPA_BLOOD_OBJECTS', 'games/halo_chupa/object_catalog.c',
                             'tools/tests/object_catalog_test.c')
