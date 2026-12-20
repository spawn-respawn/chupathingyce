"""Compare macOS simulation providers and exercise the actual checkpoint file."""
import os
import shlex
import subprocess
import unittest

from tools import test_chupa_shell as shell
from tools.test_determinism import read_hashes


def relink(output, *, clock=False, probe=False):
    """Keep the shell and content identical; swap only the providers under test."""
    def ninja(*args):
        return subprocess.check_output(['ninja', '-t', *args, 'build/chupa'], cwd=shell.ROOT, text=True)

    objects = [line.strip() for line in ninja('query').splitlines() if line.endswith('.o')]
    prefix = 'build/macos/obj/'
    if probe:
        # Redirect only the end-of-tick callback in the test executable.
        original = prefix+'chupa/games/halo/gameplay/game_time.o'
        command = shlex.split(subprocess.check_output(
            ['ninja', '-t', 'commands', '-s', original], cwd=shell.ROOT, text=True))
        obj = output.with_suffix('.o')
        command[command.index('-o')+1] = str(obj)
        command[command.index('-MF')+1] = str(obj)+'.d'
        subprocess.run([*command, '-Ddeterminism_check_tick_end=clock_replay_tick'], cwd=shell.ROOT, check=True)
        objects[objects.index(original)] = str(obj)
        hook = output.with_suffix('.hook.o')
        target = next(flag for flag in command if flag.startswith('--target='))
        subprocess.run([command[0], target, '-std=c11', '-c', 'tools/tests/clock_replay.c', '-o', hook],
                       cwd=shell.ROOT, check=True)
        objects.append(str(hook))
    else:
        # Object lookups, direct walks and the checkpoint provider must switch together.
        providers = ['games/halo/gameplay/game_time.o', 'games/halo/campaign/saved games/game_state.o',
                     'games/halo/gameplay/devices/devices.o',
                     'games/halo/gameplay/objects/widgets/light_volumes.o',
                     'games/halo/gameplay/objects/widgets/lightning.o',
                     'games/halo/gameplay/objects/widgets/widgets.o',
                     'games/halo/gameplay/objects/objects.o',
                     'games/halo/multiplayer/native/network_objects.o',
                     'games/halo/features/mods/lua_twiddlings_objects.o',
                     'games/halo/campaign/ai/actors.o',
                     'games/halo/campaign/hs/hs_runtime.o',
                     'games/halo/effects/effects.o',
                     'games/halo/effects/particles.o',
                     'games/halo/effects/contrails.o',
                     'games/halo/effects/particle_systems.o',
                     'games/halo/effects/decals.o',
                     'games/halo/gameplay/objects/widgets/flags.o',
                     'games/halo/gameplay/objects/widgets/antenna.o',
                     'games/halo/gameplay/objects/widgets/glow.o',
                     'games/halo/campaign/hs/object_lists.o']
        if not clock:
            providers.append('source/memory/data.o')
        for provider in providers:
            native, legacy = prefix+'chupa/'+provider, prefix+provider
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
        self.compare(clock=False)

    def test_clock_checkpoint(self):
        self.compare(clock=True)

    def test_logical_checkpoint(self):
        self.compare(clock=True, logical=True)

    def compare(self, *, clock, logical=False):
        fixture = shell.ConvertedShell
        fixture.setUpClass()
        self.addCleanup(fixture.doClassCleanups)
        root = fixture.root
        control = root/'legacy-control'
        relink(control, clock=clock)
        replay = shell.APP
        if clock:
            replay = root/'clock-probe'
            relink(replay, probe=True)
        runs = []
        for mode, binary in [('record', control), ('replay', replay)]:
            saves = root/mode
            saves.mkdir()
            hashes = root/(mode+'.txt')
            env = dict(fixture.env, HALO_SAVE_ROOT=str(saves), HALO_NETWORK_TEST='host:bloodgulch:slayer',
                       HALO_NETWORK_TEST_START='2', HALO_SOLO_GAME='true', HALO_DETERMINISM_SEED='17',
                       HALO_DETERMINISM_TICKS='300', HALO_DETERMINISM=f'{mode}:{root}/actions',
                       HALO_DETERMINISM_HASHES=str(hashes))
            if logical and mode == 'replay':
                env['CHUPA_LOGICAL_ONLY'] = '1'
            if mode == 'record':
                env['HALO_TEST_INPUT'] = 'bot:42'
            result = subprocess.run([binary, root], cwd=root, env=env, timeout=65, check=False,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertEqual(result.returncode, 0, result.stdout[-2000:])
            self.assertIn('loaded bloodgulch from verified resource banks', result.stdout)
            if logical and mode == 'replay':
                self.assertIn('Chupa CST1: restored at tick 120', result.stdout)
                print(next(line for line in result.stdout.splitlines() if 'Chupa CST1:' in line))
            elif clock and mode == 'replay':
                self.assertIn('Chupa clock: checkpoint restored at tick 120', result.stdout)
                self.assertIn('Chupa objects: restored at new addresses', result.stdout)
                for line in result.stdout.splitlines():
                    if 'Chupa objects: logical=' in line or 'Chupa objects: live=' in line or 'Chupa arrays:' in line:
                        print(line)
            ticks, _ = read_hashes(hashes)
            self.assertEqual(len(ticks), 300)
            runs.append(ticks)
        for expected, actual in zip(*runs, strict=True):
            self.assertEqual(expected, actual)
