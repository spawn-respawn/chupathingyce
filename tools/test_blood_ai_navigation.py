"""Exercise Blood-ported AI and navigation policies through their C adapters."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_engine.a'


BINTENT_TEST = r"""
#include "ai/behavior_intent.h"
#include <assert.h>
#include <stdio.h>
static engine_ai_behavior_result tick(void *ctx, uint32_t node, uint32_t leaf,
    struct engine_ai_behavior_intent_emitter *emitter)
{
    (void)ctx; (void)node; (void)leaf; (void)emitter;
    return ENGINE_AI_BEHAVIOR_RUNNING;
}
static void cancel(void *ctx, uint32_t node, uint32_t leaf)
{(void)ctx; (void)node; (void)leaf;}
static bool relevant(void *ctx, uint32_t node){(void)ctx; (void)node; return false;}
int main(void)
{
    struct engine_ai_behavior_intent_state state;
    struct engine_ai_intent_batch batch;
    struct engine_ai_actor_id actor = {1, 1};
    struct engine_ai_tick_context tick_ctx = {{1, 2}, 3};
    engine_ai_behavior_intent_state_init(&state);
    assert(engine_ai_intent_begin(&batch, actor, &tick_ctx, 4) == ENGINE_AI_INTENT_OK);
    struct engine_ai_behavior_node nodes[] = {{ENGINE_AI_BEHAVIOR_LEAF, 0, 0, 7}};
    struct engine_ai_behavior_definition def = {nodes, 1, 0};
    engine_ai_behavior_state behavior;
    assert(engine_ai_behavior_begin(&behavior, &def) == ENGINE_AI_BEHAVIOR_VALID);
    struct engine_ai_behavior_intent_callbacks callbacks = {0, tick, cancel, relevant, NULL};
    engine_ai_behavior_result result = 99;
    assert(engine_ai_behavior_intent_step(&state, &behavior, &def, 1, &callbacks,
        &batch, &result) == ENGINE_AI_BEHAVIOR_INTENT_OK);
    assert(result == ENGINE_AI_BEHAVIOR_RUNNING);
    assert(engine_ai_behavior_intent_cancel(&state, &behavior, &def, &callbacks,
        &batch) == ENGINE_AI_BEHAVIOR_INTENT_OK);
    struct engine_ai_rng32_state rng;
    uint32_t first = 0, second = 0;
    assert(engine_ai_rng32_seed(&rng, 42, 7) == ENGINE_AI_RNG32_OK);
    assert(engine_ai_rng32_next(&rng, &first) == ENGINE_AI_RNG32_OK);
    assert(engine_ai_rng32_next(&rng, &second) == ENGINE_AI_RNG32_OK && first != second);
    assert(engine_ai_rng32_bounded(&rng, 10, &first) == ENGINE_AI_RNG32_OK && first < 10);
    puts("behavior intent ok");
    return 0;
}
"""

INTENT_TEST = r'''
#include "ai/intent.h"
#include <assert.h>
#include <string.h>
static struct engine_ai_intent_result accept(void *context, const struct engine_ai_intent *intent)
{
    (void)context; (void)intent;
    struct engine_ai_intent_result result = {ENGINE_AI_INTENT_ACCEPTED, 0};
    return result;
}
int main(void)
{
    struct engine_ai_intent_batch batch;
    struct engine_ai_actor_id actor = {7, 1};
    struct engine_ai_tick_context tick = {{9, 42}, 5};
    uint32_t payload = 0x12345678;
    assert(engine_ai_intent_begin(&batch, actor, &tick, 2) == ENGINE_AI_INTENT_OK);
    assert(engine_ai_intent_append(&batch, 3, 1, &payload, sizeof(payload)) == ENGINE_AI_INTENT_OK);
    assert(engine_ai_intent_append(&batch, 4, 1, NULL, 0) == ENGINE_AI_INTENT_OK);
    assert(engine_ai_intent_append(&batch, 5, 1, NULL, 0) == ENGINE_AI_INTENT_FULL);
    assert(engine_ai_intent_rollback(&batch, 1) == ENGINE_AI_INTENT_OK);
    struct engine_ai_intent_report report;
    assert(engine_ai_intent_execute(&batch, &tick, &report, NULL, accept) == ENGINE_AI_INTENT_OK);
    assert(report.count == 1 && report.results[0].outcome == ENGINE_AI_INTENT_ACCEPTED);
    assert(engine_ai_intent_execute(&batch, &tick, &report, NULL, accept) == ENGINE_AI_INTENT_CONSUMED);
    return 0;
}
'''

@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood engine archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build engine first')
class BloodAiNavigationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        cls.cc = cc
        symbols = subprocess.check_output(['nm', '-gU', str(ARCHIVE)])
        if b'chupa_blood_ai_intent_begin' not in symbols:
            raise unittest.SkipTest('engine archive was built without Blood AI')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root = Path(cls.tmp.name)

    def run_fixture(self, name, source, extra=()):
        test = self.root / (name + '.c')
        test.write_text(source)
        binary = self.root / name
        subprocess.run([self.cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
            '-Iengine', '-DCHUPA_BLOOD_AI=1', '-DCHUPA_BLOOD_NAVIGATION=1',
            str(test), *map(str, extra), str(ARCHIVE), '-lm', '-o', str(binary)],
            cwd=ROOT, check=True, timeout=120)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=60)

    def test_blood_ai_policy_fixtures(self):
        for fixture in ('tools/test_engine_ai_aim_claims.c',
                        'tools/test_engine_ai_fire_control.c',
                        'tools/test_engine_ai_utility.c'):
            with self.subTest(fixture=Path(fixture).name):
                self.run_fixture(Path(fixture).stem, Path(fixture).read_text())

    def test_blood_ai_behavior_and_navigation(self):
        for fixture in ('tools/test_engine_ai_behavior.c',
                        'tools/test_engine_ai_navigation.c',
                        'tools/test_engine_ai_traversal.c'):
            with self.subTest(fixture=Path(fixture).name):
                self.run_fixture(Path(fixture).stem, Path(fixture).read_text())
        self.run_fixture('blood_intent', INTENT_TEST)
        self.run_fixture('blood_behavior_intent', BINTENT_TEST)

if __name__ == '__main__':
    unittest.main()
