"""Start the native Chupa world viewer with the converted Blood Gulch catalog."""
import argparse
import os
import subprocess
from pathlib import Path


def run(root, viewer, capture, menu=False):
    root = root.resolve(strict=True)
    if any(root.glob('*.map')) or (root / 'source').exists():
        raise ValueError('use a converted directory without source maps')
    if menu and capture:
        raise ValueError('--capture is for the portable viewer; use HALO_SCREENSHOT_DIR for the live shell')
    env = os.environ.copy()
    if capture:
        capture = capture.resolve()
        if capture.suffix.lower() != '.bmp':
            raise ValueError('capture must be a .bmp path')
        capture.parent.mkdir(parents=True, exist_ok=True)
        env['CHUPA_CAPTURE'] = str(capture)
    mode = '--world-smoke' if capture else '--world'
    if menu:
        args = ['.']
    else:
        args = [mode, '.', 'world/bloodgulch.map']
    subprocess.run([viewer.resolve(strict=True), *args], cwd=root, env=env, check=True)
    if capture:
        print(f'Blood Gulch capture: {capture}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path)
    parser.add_argument('--menu', action='store_true', help='start Chupa at the title menu')
    parser.add_argument('--viewer', type=Path)
    parser.add_argument('--capture', type=Path)
    args = parser.parse_args()
    try:
        if not args.menu and not args.viewer:
            parser.error('provide a --world viewer with --viewer or use --menu')
        viewer = args.viewer or Path('build/chupa')
        default = (os.environ.get('CHUPA_CONTENT', 'build/chupa-content') if args.menu else
                   os.environ.get('CHUPA_BLOODGULCH', 'build/bg-demo/standalone'))
        run(args.root or Path(default), viewer, args.capture, args.menu)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
