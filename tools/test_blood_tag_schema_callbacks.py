"""Compare the C and Blood deferred schema checks on identical Xbox and PC tags."""
import ctypes
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROBES = ROOT / 'tools/tests/blood'
BASE = 0x80000000
ROOT_OFFSET = 128
CHILD = 2048


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood staticlib targets native macOS arm64')
@unittest.skipUnless(shutil.which('blood'), 'blood compiler not installed')
class BloodTagSchemaCallbacksTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('clang') or shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('clang required')
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        work = Path(tmp.name)

        # Compile a test-only export in the tags package to reach the checks pass
        # without exposing validator internals in the production ABI.
        halo = ROOT / 'games/halo_blood'
        package = shutil.copytree(halo / 'tags', work / 'tags')
        shutil.copyfile(PROBES / 'tag_schema_callbacks.blood.in', package / 'probe.blood')
        (work / 'workspace.blood').write_text('Workspace { members: ["tags"] }')
        (package / 'package.blood').write_text('''Package {
    name: "chupa.halo"
    version: "0.1.0"
    entry: "chupa.halo"
    ffi: Ffi { symbols: ["schema_blood"] }
}
''')
        archive = work / 'schema.a'
        subprocess.run([
            'blood', 'build', 'chupa.halo', '--emit', 'staticlib', '--release',
            '--target=arm64-apple-macos15.0', '--rt-prefix=schema', '-o', archive,
        ], cwd=work, check=True, timeout=180)

        # Rebase embedded 32-bit pointers onto each Python-owned byte buffer.
        prefix = work / 'address.h'
        prefix.write_text('extern unsigned long long schema_address_base;\n'
                          '#define XBOX_ADDRESS_SPACE_BASE schema_address_base\n')
        sources = ['groups', 'pc', 'objects', 'models', 'collision', 'render', 'effects', 'scenario']
        library = work / 'callbacks.dylib'
        subprocess.run([
            cc, '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions', '-fcommon',
            '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT', '-D_ANSI_SOURCE', '-D__STRICT_ANSI__',
            '-DHALO_CONSOLE_NO_DEBUG_ASSERTS', '-DHALO_CUSTOM_EDITION', '-DBUILDING_CSERIES',
            '-Wno-everything', '-include', prefix, '-include', 'port/linux/include/halo_linux_prefix.h',
            '-Iport/linux/include', '-Iport/linux/game', '-Isource', '-Isource/cseries', '-Isource/math',
            '-Igames/halo', '-Igames/halo/tags', '-Igames/halo/tags/schema', '-Igames/halo/gameplay',
            '-Igames/halo/gameplay/objects', '-Igames/halo/physics', '-Igames/halo/maps',
            '-Igames/halo/maps/scenario', '-Igames/halo/campaign', '-Iengine',
            '-fvisibility=hidden', '-dynamiclib', '-Wl,-dead_strip', '-Wl,-u,_schema_blood',
            PROBES / 'tag_schema_callbacks.c',
            *(f'games/halo/tags/schema/tag_schema_{name}.c' for name in sources),
            archive, '-o', library,
        ], cwd=ROOT, check=True, timeout=60)
        cls.lib = ctypes.CDLL(str(library))
        for run in (cls.lib.schema_c, cls.lib.schema_blood):
            run.argtypes = [ctypes.c_bool, ctypes.c_void_p, ctypes.c_size_t]
            run.restype = ctypes.c_int32

    def run_callback(self, callback, pc, tags):
        data = (ctypes.c_ubyte * len(tags)).from_buffer_copy(tags)
        result = callback(pc, data, len(data))
        self.assertGreaterEqual(result, 0, 'no schema check dispatched')
        # Low bit: refused. Remaining bits: number of logged corrections.
        return divmod(result, 2), bytes(data)

    def check_callbacks(self, group, *fields, corrections: int | tuple[int, int] = 0, refused=False):
        for pc in (False, True):
            with self.subTest(group=group, pc=pc, fields=fields):
                # Single instance at +64; fields are relative to its root, including
                # child records addressed by the embedded block pointers.
                tags = bytearray(4096)
                struct.pack_into('<I8xi', tags, 0, BASE + 64, 1)
                struct.pack_into('<I', tags, 36 if pc else 32, 0x74616773)
                struct.pack_into('<IiiiII', tags, 64, int.from_bytes(group.encode(), 'big'),
                                 -1, -1, 0, BASE + 100, BASE + ROOT_OFFSET)
                for offset, fmt, *values in fields:
                    struct.pack_into('<' + fmt, tags, ROOT_OFFSET + offset, *values)

                expected, reference = self.run_callback(self.lib.schema_c, pc, tags)
                actual, blood = self.run_callback(self.lib.schema_blood, pc, tags)
                count = corrections[pc] if isinstance(corrections, tuple) else corrections
                self.assertEqual(expected, (count, refused))
                self.assertEqual(actual, expected)
                if blood != reference:
                    offset = next(i for i in range(len(tags)) if blood[i] != reference[i])
                    self.fail(f'cache byte {offset:#x}: C {reference[offset]:#04x}, '
                              f'Blood {blood[offset]:#04x}, input {tags[offset]:#04x}')

    def test_object_type_and_dialogue_padding(self):
        self.check_callbacks('bipd', (0, 'h', 5), (52, 'i', -1), corrections=1)
        self.check_callbacks('udlg', (60, 'i', 9), (76, 'i', 7))

    def test_weapon_magazines_check_uses_definition_root(self):
        # The weapon substructure starts at +776. Leave a shotgun-shaped
        # decoy at its relative offset to catch writes to the enclosing item.
        for count in (0, 1):
            self.check_callbacks('weap', (0, 'h', 2), (474, 'h', 1), (1250, 'h', 1),
                                 (1264, 'iI', count, BASE + CHILD if count else 0),
                                 corrections=1 - count)

    def test_actor_variant_grenade_type_check(self):
        for grenade in (1, 2, 3, 4, 0x7072):
            self.check_callbacks('actv', (384, 'h', grenade), corrections=(0, int(grenade in (2, 3))))

    def test_model_node_cycle_and_animation_frame_repairs(self):
        self.check_callbacks('mode', (184, 'iI', 1, BASE + CHILD),
                             (CHILD - ROOT_OFFSET + 32, 'hhh', -1, 0, -1), corrections=1)
        self.check_callbacks('antr', (116, 'iI', 1, BASE + CHILD),
                             (CHILD - ROOT_OFFSET + 34, 'hhh', -1, 0, 1),
                             (CHILD - ROOT_OFFSET + 56, 'h', -1), corrections=2)

    def test_render_shader_types_flag_bounds_and_contrail_rates(self):
        self.check_callbacks('sgla', (36, 'h', 8), corrections=(0, 1))
        self.check_callbacks('flag', (12, 'hh', 40, 39))
        self.check_callbacks('flag', (12, 'hh', 41, 40), corrections=1)
        self.check_callbacks('cont', (4, 'f', -1), (24, 'h', 3), (44, 'f', 2000),
                             (64, 'hh', -1, 2), corrections=5)

    def test_sound_split_flag_and_promotion(self):
        self.check_callbacks('snd!', (0, 'I', 0x80000000), (128, 'h', -1), corrections=(2, 1))

    def test_scenario_check_object_names(self):
        self.check_callbacks('scnr', (516, 'iI', 2, BASE + CHILD),
                             (CHILD - ROOT_OFFSET + 32, 'hh', -1, -1),
                             (CHILD - ROOT_OFFSET + 68, 'hh', 1, 0), corrections=1)

    def test_refuse_abstract_shader_missing_globals_and_empty_structure_bsp(self):
        for group in ('shdr', 'matg', 'sbsp'):
            self.check_callbacks(group, refused=True)


if __name__ == '__main__':
    unittest.main()
