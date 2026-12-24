"""Exercise C adapters for the Blood ported core, physics, audio, media and sample units."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_engine.a'
SHELL = ROOT / 'build/engine/libchupa_shell_blood.a'


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodRemainingTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        symbols = subprocess.check_output(['nm', '-gU', str(ARCHIVE)])
        if b'chupa_blood_audio_xbox_adpcm_decode_block' not in symbols:
            raise unittest.SkipTest('engine archive was built without Blood')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)

    def build(self, name, sources, libs=(), includes=('-Iengine',)):
        binary = self.root / name
        subprocess.run([self.cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        *includes, *map(str, sources), *map(str, libs), '-lm',
                        '-o', str(binary)], cwd=ROOT, check=True, timeout=120)
        return binary

    def run_test(self, binary):
        result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_existing_engine_unit_tests_through_blood(self):
        fixtures = (
            'tools/tests/pose_test.c',
            'tools/tests/submission3_test.c',
            'tools/tests/engine_runtime_split_test.c',
            'tools/tests/engine_foundation_test.c',
            'tools/tests/ima_adpcm_test.c',
            'tools/tests/engine_serialization_math_test.c',
            'tools/tests/engine_math_runtime_test.c',
            'tools/tests/engine_services_test.c',
            'tools/tests/engine_view_geometry_test.c',
            'tools/tests/entity_snapshot_test.c',
            'tools/tests/datum_test.c',
        )
        for fixture in fixtures:
            with self.subTest(fixture=Path(fixture).name):
                binary = self.build(Path(fixture).stem, [fixture], [ARCHIVE])
                self.run_test(binary)

    def test_entity_object_store_through_blood(self):
        binary = self.build('object-store', [
            'tools/tests/object_store_test.c',
            'tools/tests/pilot/object_store.c',
        ], [ARCHIVE])
        self.run_test(binary)

    def test_world_checkpoint_schema_and_crc_through_blood(self):
        binary = self.build('world-checkpoint', [
            'tools/tests/world_checkpoint_test.c',
            'tools/tests/pilot/world_checkpoint.c',
            'tools/tests/pilot/object_store.c',
            'games/halo/state/simulation_pools.c',
            'engine/state/registry.c',
            'engine/entities/datum.c',
            'engine/memory/block_pool.c',
            'engine/serialization/datum_checkpoint.c',
        ], [ARCHIVE])
        self.run_test(binary)

    def test_media_parser_through_blood(self):
        binary = self.build('modern-media', [
            'tools/tests/modern_media_test.c',
            'games/halo/assets/media/modern_media.c',
            'games/halo/assets/media/media_catalog.c',
            'engine/assets/asset_source.c',
        ], [ARCHIVE], includes=('-Iengine', '-I.'))
        self.run_test(binary)

    @unittest.skipUnless(SHELL.is_file(), 'build the converted Blood shell archive first')
    def test_sample_catalog_adapter_through_blood(self):
        symbols = subprocess.check_output(['nm', '-gU', str(SHELL)])
        if b'chupa_blood_halo_sample_catalog' not in symbols:
            raise unittest.SkipTest('shell archive lacks the Blood sample catalog')
        stub = self.root / 'shell_stub.c'
        stub.write_text('''#include <stdbool.h>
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
''')
        binary = self.build('sample-catalog', [
            'tools/tests/sample_catalog_test.c',
            'games/halo/assets/media/v5/sample_catalog.c',
            'games/halo/assets/media/media_catalog.c',
            'engine/assets/asset_source.c',
            stub,
        ], [SHELL], includes=('-Iengine', '-I.', '-DCHUPA_BLOOD_SAMPLES=1'))
        self.run_test(binary)


if __name__ == '__main__':
    unittest.main()
