"""Compare Blood prioritization and playback with the private routines in the original manager."""
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood staticlib targets native macOS arm64')
@unittest.skipUnless(shutil.which('blood') and shutil.which('clang'), 'requires Blood and clang')
class BloodSoundManagerTest(unittest.TestCase):
    def test_playback(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive = Path(tmp) / 'halo.a'
            binary = Path(tmp) / 'playback'
            subprocess.run([
                'blood', 'build', 'chupa.halo', '--emit', 'staticlib', '--release',
                '--target=arm64-apple-macos15.0', '--rt-prefix=chupa_halo', '-o', archive,
            ], cwd=ROOT, check=True, timeout=180)
            # Keep the reference prioritization and playback paths, not the full game.
            # Do not require the rest of Halo or the Xbox DirectSound host to link.
            subprocess.run([
                'clang', '-std=gnu11', '-O2', '-fshort-wchar', '-fms-extensions', '-fcommon',
                '-D_FORTIFY_SOURCE=0', '-DHALO_64BIT', '-DHALO_CUSTOM_EDITION',
                '-D_ANSI_SOURCE', '-D__STRICT_ANSI__', '-DHALO_CONSOLE_NO_DEBUG_ASSERTS',
                # Legacy XDK and port headers.
                '-Wno-duplicate-decl-specifier', '-Wno-ignored-attributes', '-Wno-visibility',
                '-Wno-macro-redefined', '-Wno-nonportable-include-path',
                '-include', 'port/linux/include/halo_linux_prefix.h',
                '-Iport/linux/include', '-Iport/linux/game', '-Iport/include/xdk',
                '-Isource', '-Isource/cseries', '-Isource/math', '-Isource/memory',
                '-Igames/halo', '-Igames/halo/sound', '-Igames/halo/tags',
                '-Igames/halo/gameplay/objects', '-Igames/halo/gameplay',
                '-Igames/halo/physics', '-Igames/halo/maps/scenario', '-Iengine',
                'tools/tests/blood/sound_manager_differential.c',
                'games/halo_blood/adapters/sound/sound_manager.c', archive,
                '-Wl,-dead_strip', '-lm', '-o', binary,
            ], cwd=ROOT, check=True, timeout=60)
            subprocess.run([binary], cwd=ROOT, check=True, timeout=30)


if __name__ == '__main__':
    unittest.main()
