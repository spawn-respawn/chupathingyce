"""Compare macOS simulation providers and exercise the actual checkpoint file."""
import os
import shlex
import subprocess
import unittest
from pathlib import Path

from tools import test_chupa_shell as shell
from tools.test_determinism import read_hashes


def instrument_clock(output, objects, original, *, campaign, probe):
    """Observe the same barrier on both campaign clocks, including stock."""
    command = shlex.split(subprocess.check_output(
        ['ninja', '-t', 'commands', '-s', original], cwd=shell.ROOT, text=True))
    obj = output.with_suffix('.o')
    command[command.index('-o')+1] = str(obj)
    command[command.index('-MF')+1] = str(obj)+'.d'
    flags = ['-Dgame_time_update=campaign_time_update',
             '-Dgame_time_initialize_for_new_map=campaign_start_clock'] if campaign else []
    if not probe:
        command.remove('-DCHUPA_SHELL')
    callback = 'campaign_tick' if campaign else 'clock_replay_tick'
    subprocess.run([*command, *flags, f'-Ddeterminism_check_tick_end={callback}'], cwd=shell.ROOT, check=True)
    objects[objects.index(original)] = str(obj)
    if campaign:
        command.append('-DCAMPAIGN_TEST')
        observer = output.with_suffix('.combat.o')
        command[command.index('-c')+1] = 'tools/tests/campaign_replay.c'
        command[command.index('-o')+1] = str(observer)
        command[command.index('-MF')+1] = str(observer)+'.d'
        subprocess.run(command, cwd=shell.ROOT, check=True)
        objects.append(str(observer))
    if probe:
        hook = output.with_suffix('.hook.o')
        target = next(flag for flag in command if flag.startswith('--target='))
        subprocess.run([command[0], target, '-std=c11', '-c', 'tools/tests/clock_replay.c', '-o', hook],
                       cwd=shell.ROOT, check=True)
        objects.append(str(hook))


def relink(output, *, clock=False, probe=False, campaign=False):
    """Keep the shell and content identical; swap only the providers under test."""
    def ninja(*args):
        return subprocess.check_output(['ninja', '-t', *args, 'build/chupa'], cwd=shell.ROOT, text=True)

    objects = [line.strip() for line in ninja('query').splitlines() if line.endswith('.o')]
    prefix = 'build/macos/obj/'
    if probe or campaign:
        instrument_clock(output, objects, prefix+'chupa/source/gameplay/game_time.o',
                         campaign=campaign, probe=probe)
    if not probe:
        # Object lookups, direct walks and the checkpoint provider must switch together.
        providers = ['source/gameplay/game_time.o', 'source/campaign/saved games/game_state.o',
                     'source/gameplay/devices/devices.o',
                     'source/gameplay/objects/widgets/light_volumes.o',
                     'source/gameplay/objects/widgets/lightning.o',
                     'source/gameplay/objects/widgets/widgets.o',
                     'source/gameplay/objects/objects.o',
                     'source/multiplayer/native/network_objects.o',
                     'source/features/mods/lua_twiddlings_objects.o',
                     'source/gameplay/players.o',
                     'source/gameplay/player_control.o',
                     'source/gameplay/game_allegiance.o',
                     'source/campaign/ai/ai.o',
                     'source/campaign/ai/props.o',
                     'source/campaign/ai/encounters.o',
                     'source/campaign/ai/ai_communication.o',
                     'source/campaign/cutscene/recorded_animations.o',
                     'source/campaign/ai/actors.o',
                     'source/campaign/hs/hs_runtime.o',
                     'source/effects/effects.o',
                     'source/effects/particles.o',
                     'source/effects/contrails.o',
                     'source/effects/particle_systems.o',
                     'source/effects/decals.o',
                     'source/gameplay/objects/widgets/flags.o',
                     'source/gameplay/objects/widgets/antenna.o',
                     'source/gameplay/objects/widgets/glow.o',
                     'source/campaign/hs/object_lists.o']
        if not clock:
            providers.append('source/memory/data.o')
        if campaign:
            # Wrap the stock clock too, so record and replay observe the same barrier.
            providers.remove('source/gameplay/game_time.o')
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
    def test_beach_assault(self):
        self.campaign('b30', combat=True)

    def test_night_approach(self):
        self.campaign('a50', combat=False)

    def campaign(self, level, *, combat):
        banks = Path(os.environ['CHUPA_TEST_BANKS']).resolve()
        if not (banks/level).is_dir():
            self.skipTest(f'import {level}.map with chupa-import')
        fixture = shell.ConvertedShell
        fixture.setUpClass(levels=('ui', level))
        self.addCleanup(fixture.doClassCleanups)
        root = fixture.root
        (root/'init.txt').write_text(f'map_name levels\\{level}\\{level}\n')
        runs = []
        for mode in ('record', 'replay'):
            binary = root/mode
            relink(binary, campaign=True, probe=mode == 'replay')
            saves = root/(mode+'-saves')
            saves.mkdir()
            hashes = root/(mode+'.txt')
            env = dict(fixture.env, HALO_SAVE_ROOT=str(saves), HALO_NULL_RENDERER='1', HALO_NO_AUDIO='1',
                       HALO_DETERMINISM_SEED='17', HALO_DETERMINISM_TICKS='2400',
                       HALO_DETERMINISM=f'{mode}:{root}/actions', HALO_DETERMINISM_HASHES=str(hashes))
            if not combat:
                env['CHUPA_NIGHT_APPROACH'] = '1'
            result = subprocess.run([binary, root], cwd=root, env=env, timeout=65,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertEqual(result.returncode, 0, result.stdout[-2000:])
            self.assertIn(f'loaded {level} from verified resource banks', result.stdout)
            ticks, _ = read_hashes(hashes)
            self.assertEqual(len(ticks), 2400)
            rows = [line.split()[1:] for line in result.stdout.splitlines() if line.startswith('combat ')]
            self.assertEqual(len(rows), len(ticks))
            for i, row in enumerate(rows):
                self.assertEqual(int(row[0]), i)
            if mode == 'replay':
                restored = [line for line in result.stdout.splitlines() if line.startswith('campaign CST1 restored ')]
                self.assertEqual(len(restored), 1)
                tick = int(restored[0].split()[3])
                self.assertLess(tick, len(rows)-300)
                humans, enemies, firing, damaged, dead = map(int, rows[tick][4:])
                self.assertGreater(min(humans, enemies), 0)
                if combat:
                    self.assertGreater(min(firing, damaged), 0)
                    self.assertTrue(any(int(row[-1]) > dead for row in rows[tick+1:]))
                else:
                    self.assertEqual(firing + damaged, 0)
                print(level, restored[0], 'active teams:', humans, enemies)
            runs.append(zip(ticks, rows, strict=True))
        for expected, actual in zip(*runs, strict=True):
            self.assertEqual(expected, actual)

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
