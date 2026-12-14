"""Bake the original port's ring_loop, with widgets excluded, for converted-only playback."""
import argparse
import os
import shutil
import struct
import subprocess
import tempfile
import time
from pathlib import Path

from defusedxml import ElementTree as ET
from PIL import Image

if __package__:
    from .halo_maps import Cache
else:
    from halo_maps import Cache

ROOT = Path(__file__).resolve().parents[1]
MENU = Path('chupathingy/main_menu.xml')


def duration(cache):
    """Sum actual sleep operands of the Xbox UI continuous camera script (30 Hz)."""
    scenario = next(p for kind, _, p in cache.tags if kind == 'scnr')
    script = next(p for p in cache.array(scenario+1180, 92) if cache.name(p) == 'ring_loop')
    syntax = cache.ptr(scenario+1152)
    strings = cache.ptr(scenario+1172)
    nodes = cache.block(syntax+56, (cache.u32(scenario+1140)-56)//20, 20)

    def node(index):
        _, _, _, _, sibling, name, value = struct.unpack_from('<4H3I', cache.data, nodes[index & 65535])
        return sibling & 65535, name, value

    head = node(cache.u32(script+36))[2]
    index = node(head)[0]
    ticks = 0
    for _ in range(len(nodes)):
        if index == 65535:
            break
        index, _, call = node(index)
        arg, name, _ = node(call)
        op = cache.name(strings+name)
        if op == 'sleep':
            ticks += node(arg)[2] & 65535
        elif op != 'camera_set':
            raise ValueError(f'unexpected ring_loop operation: {op}')
    if index != 65535 or not 0 < ticks <= 3600:
        raise ValueError('invalid ring_loop length')
    return round(1000*ticks/30)


def capture(binary, ui, output):
    length = duration(Cache(ui.read_bytes()))
    # The first camera_set starts stationary. Keep the following pass's
    # moving approach to that camera instead of cutting back to frame zero.
    end = length + 20000
    output = output.resolve()
    output.mkdir(parents=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        root = Path(temp)
        saves, frames = root/'saves', root/'frames'
        frames.mkdir()
        (root/'maps').mkdir()
        shutil.copyfile(ui, root/'maps/ui.map')
        override = saves/'menus'/MENU
        override.parent.mkdir(parents=True)
        tree = ET.parse(ROOT/'port/assets/menus'/MENU)
        widget = tree.find("widget[@name='chupathingy/main_menu']")
        if widget is None:
            raise ValueError('missing main menu')
        for child in widget.findall('child'):
            widget.remove(child)
        tree.write(override)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO_')}
        env.update(HALO_DATA_ROOT=str(root), HALO_SAVE_ROOT=str(saves), HALO_LAUNCHER_SHOW='never',
                   HALO_UPDATE_AUTO='false', HALO_NET_ONLINE='false', HALO_NET_MAPS_URL='',
                   HALO_RENDERER='gl', HALO_DISPLAY_MODE='windowed', HALO_WINDOW_SIZE='1280x720',
                   HALO_SCREENSHOT_DIR=str(frames), HALO_SCREENSHOT_EVERY='3', HALO_VOLUME='0',
                   HALO_EXIT_AFTER=str(end//1000+6), HALO_MENUS='chupathingy')
        times = []
        with (root/'log').open('w') as log, subprocess.Popen([binary.resolve()], cwd=root, env=env,
                stdout=log, stderr=subprocess.STDOUT) as game:
            try:
                deadline = time.monotonic()+end/1000+45
                while time.monotonic() < deadline:
                    files = sorted(frames.glob('frame*.bmp'))
                    done = game.poll() is not None
                    for path in files if done else files[:-1]:  # leave the writer's latest file alone
                        stamp = path.stat().st_mtime_ns
                        if not times or stamp-times[0] < end*1000000:
                            with Image.open(path) as im:
                                if (times or im.resize((1, 1)).convert('L').tobytes()[0] > 5) and (
                                        not times or stamp-times[-1] >= 25000000):
                                    if abs(im.width/im.height-16/9) > .01:
                                        raise ValueError(f'expected 16:9 output, got {im.size}')
                                    im.resize((1280, 720), Image.Resampling.BILINEAR).save(
                                        output/f'{len(times):04}.jpg', quality=95, subsampling=0)
                                    times.append(stamp)
                        path.unlink()
                    if done:
                        break
                    time.sleep(.02)
                else:
                    raise TimeoutError('original port did not exit')
            finally:
                if game.poll() is None:
                    game.terminate()
        if game.returncode or 'main_menu.xml replaces' not in (root/'log').read_text(errors='replace'):
            raise RuntimeError((root/'log').read_text(errors='replace')[-2500:])
        stamps = [(stamp-times[0])//1000000 for stamp in times]
        if not stamps or stamps[-1] < end-500 or len(stamps) > 4096:
            raise ValueError(f'incomplete title capture: {len(stamps)} frames')
        (output/'times.bin').write_bytes(struct.pack(f'<III{len(stamps)}I', end, length, len(stamps), *stamps))
        print(f'ring_loop: {len(stamps)} frames over {length} ms')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary', type=Path)
    parser.add_argument('ui', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    capture(args.binary, args.ui, args.output)
