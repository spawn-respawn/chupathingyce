"""Replay a converted-only match with the two macOS datum providers."""
import os
import shlex
import subprocess
import unittest

from tools import test_chupa_shell as shell
from tools.test_determinism import read_hashes


def legacy_control(output):
    """Relink the same shell, changing only the allocator translation unit."""
    def ninja(*args):
        return subprocess.check_output(['ninja', '-t', *args, 'build/chupa'], cwd=shell.ROOT, text=True)

    objects = [line.strip() for line in ninja('query').splitlines() if line.endswith('.o')]
    native = 'build/macos/obj/chupa/source/memory/data.o'
    legacy = 'build/macos/obj/source/memory/data.o'
    if objects.count(native) != 1 or legacy in objects:
        raise RuntimeError('Expected the single-architecture macOS converted shell')
    objects[objects.index(native)] = legacy
    subprocess.run(['ninja', legacy], cwd=shell.ROOT, check=True)
    args = shlex.split(ninja('commands', '-s'))
    args[args.index('-o')+1] = str(output)
    response = output.with_suffix('.rsp')
    response.write_text(shlex.join(objects))
    args[args.index('@build/chupa.rsp')] = '@'+str(response)
    subprocess.run(args, cwd=shell.ROOT, check=True)


@unittest.skipUnless(os.getenv('CHUPA_TEST_BANKS'), 'requires macOS build/chupa and converted banks')
class DatumParity(unittest.TestCase):
    def test_replay(self):
        fixture = shell.ConvertedShell
        fixture.setUpClass()
        self.addCleanup(fixture.doClassCleanups)
        root = fixture.root
        control = root/'legacy-control'
        legacy_control(control)
        runs = []
        for mode, binary in [('record', control), ('replay', shell.APP)]:
            saves = root/mode
            saves.mkdir()
            hashes = root/(mode+'.txt')
            env = dict(fixture.env, HALO_SAVE_ROOT=str(saves), HALO_NETWORK_TEST='host:bloodgulch:slayer',
                       HALO_NETWORK_TEST_START='2', HALO_SOLO_GAME='true', HALO_DETERMINISM_SEED='17',
                       HALO_DETERMINISM_TICKS='300', HALO_DETERMINISM=f'{mode}:{root}/actions',
                       HALO_DETERMINISM_HASHES=str(hashes))
            if mode == 'record':
                env['HALO_TEST_INPUT'] = 'bot:42'
            result = subprocess.run([binary, root], cwd=root, env=env, timeout=65, check=False,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertEqual(result.returncode, 0, result.stdout[-2000:])
            self.assertIn('loaded bloodgulch from verified resource banks', result.stdout)
            ticks, _ = read_hashes(hashes)
            self.assertEqual(len(ticks), 300)
            runs.append(ticks)
        for expected, actual in zip(*runs, strict=True):
            self.assertEqual(expected, actual)
