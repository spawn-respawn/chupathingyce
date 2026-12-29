#!/usr/bin/env python3
r"""Offline screenshots from the original C game, not the Blood renderer.

From the repo root on macOS:
  git worktree add --detach build/reference-main main
  export PATH="$PWD/.venv/bin:$PATH"
  (cd build/reference-main && python3 configure.py --no-macos-metal && ninja build/macos/chupathingy)
  .venv/bin/python tools/reference_gallery.py
  open build/reference-gl/index.html
Pass individual state names to recapture a subset. See manifest.json for provenance.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
TREE = ROOT / 'build/reference-main'
GAME = TREE / 'build/macos/chupathingy'
STATES = {
    'home': '', 'profiles': 'chupathingy/profiles/screen',
    'settings': 'chupathingy/settings/profile_edit_screen',
    'controls': 'chupathingy/settings/controls_setup_screen',
    'video': 'chupathingy/settings/video_settings_screen',
    'audio': 'chupathingy/settings/audio_settings_screen',
    'network-settings': 'chupathingy/settings/network_setup_screen',
    'a10': r'levels\a10\a10', 'a30': r'levels\a30\a30',
    'b30': r'levels\b30\b30', 'bloodgulch': 'bloodgulch', 'sidewinder': 'sidewinder',
}


def capture(out, maps, name):
    target = STATES[name]
    level = bool(target and '/' not in target)
    if level and not (maps / (name + '.map')).is_file():
        raise FileNotFoundError(name + '.map')
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        data = Path(tmp)
        (data / 'maps').symlink_to(maps, target_is_directory=True)
        shots = data / 'shots'
        shots.mkdir()
        save = data / 'save'
        save.mkdir()
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO_')}
        env.update(HOME=str(save), HALO_DATA_ROOT=str(data), HALO_SAVE_ROOT=str(save),
                   HALO_SCREENSHOT_DIR=str(shots), HALO_SCREENSHOT_EVERY='30',
                   HALO_SCREENSHOT_WINDOW='1', HALO_MAX_FPS='60',
                   HALO_EXIT_AFTER='12' if level else '8', HALO_RENDERER='gl',
                   HALO_DISPLAY_MODE='windowed', HALO_WINDOW_SIZE='1280x720',
                   HALO_HIDDEN_WINDOW='1', HALO_LAUNCHER_SHOW='never', HALO_SKIP_INTRO='true',
                   HALO_PREPARE_SHADERS='false', HALO_MENUS='chupathingy', HALO_VOLUME='0',
                   HALO_UPDATE_AUTO='false', HALO_NET_ONLINE='false', HALO_NET_ALLOW_UPNP='false',
                   HALO_NET_REPORT_EVENTS='false', HALO_NET_REPORT_GAMES='false',
                   HALO_NET_JOIN_FROM_CLIPBOARD='false')
        if level:
            (data / 'init.txt').write_text(f'map_name {target}\n')
        elif target:
            env['HALO_MENU_OPEN'] = target
        log = out / f'{name}.log'
        with log.open('wb') as stream:
            subprocess.run(['/usr/bin/sandbox-exec', '-p',
                            '(version 1)(allow default)(deny network-outbound (remote ip "*:*"))',
                            GAME], cwd=data, env=env, stdout=stream, stderr=subprocess.STDOUT,
                           check=True, timeout=90)
        frames = sorted(shots.glob('*.bmp'), key=lambda p: p.stat().st_mtime_ns)
        if not frames:
            raise RuntimeError(f'No frames; see {log}')
        frame = frames[-1]
        with Image.open(frame) as image:
            image.convert('RGB').save(out / f'{name}.png')
            return dict(target=target or 'main menu', frame=frame.name, size=image.size,
                        file=f'{name}.png', seconds=env['HALO_EXIT_AFTER'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--maps', type=Path, default=Path.home() / 'Library/Application Support/ChupathingyCE/maps')
    parser.add_argument('--output', type=Path, default=ROOT / 'build/reference-gl')
    parser.add_argument('--index-only', action='store_true', help='Rebuild gallery from existing manifest')
    parser.add_argument('states', nargs='*', help=', '.join(STATES))
    args = parser.parse_args()
    if not GAME.is_file() or not (args.maps / 'ui.map').is_file():
        parser.error(f'Need {GAME} and {args.maps}/ui.map')
    if set(args.states) - STATES.keys():
        parser.error('Unknown state; see --help')
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest = out / 'manifest.json'
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=TREE, text=True).strip()
    digest = hashlib.sha256(GAME.read_bytes()).hexdigest()
    info = dict(revision=revision, executable_sha256=digest, renderer='gl', states={})
    if manifest.exists():
        old = json.loads(manifest.read_text())
        if old['executable_sha256'] != digest:
            parser.error('Different executable; specify a fresh --output folder')
        info['states'] = old['states']
    if args.index_only and not manifest.exists():
        parser.error('No capture manifest')
    for name in ([] if args.index_only else args.states or STATES):
        print('Capturing', name, flush=True)
        info['states'][name] = capture(out, args.maps.resolve(), name)
        manifest.write_text(json.dumps(info, indent=2) + '\n')
    write_index(out, info, revision)
    print(out / 'index.html')


def write_index(out, info, revision):
    cards = ''.join(f'<a href="{s}.png"><img src="{s}.png">{s}</a>'
                        for s in STATES if s in info['states'])
    (out / 'index.html').write_text(f'''<!doctype html><meta charset="utf-8">
<title>ChupathingyCE | OpenGL references</title><style>body{{background:#10161e;color:white;font:16px system-ui;margin:3%}}main{{display:grid;grid-template-columns:repeat(auto-fit,minmax(340px,1fr));gap:24px}}img{{width:100%;display:block;margin-bottom:8px}}a{{color:#9ddcff}}</style>
<h1>ChupathingyCE · macOS OpenGL</h1><p>{revision} · offline · <a href="manifest.json">Capture details</a></p><main>{cards}</main>''')


if __name__ == '__main__':
    main()
