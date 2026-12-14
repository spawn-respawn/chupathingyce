"""Start the native Chupa world viewer with the converted Blood Gulch catalog."""
import argparse
import os
import subprocess
from pathlib import Path


def run(root, viewer, capture):
    root = root.resolve(strict=True)
    if any(root.glob('*.map')) or (root / 'source').exists():
        raise ValueError('use a converted directory without source maps')
    env = os.environ.copy()
    if capture:
        capture = capture.resolve()
        if capture.suffix.lower() != '.bmp':
            raise ValueError('capture must be a .bmp path')
        capture.parent.mkdir(parents=True, exist_ok=True)
        env['CHUPA_CAPTURE'] = str(capture)
    mode = '--world-smoke' if capture else '--world'
    subprocess.run([viewer.resolve(strict=True), mode, '.', 'world/bloodgulch.map'],
                   cwd=root, env=env, check=True)
    if capture:
        print(f'Blood Gulch capture: {capture}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=os.environ.get('CHUPA_BLOODGULCH', 'build/bg-demo/standalone'))
    parser.add_argument('--viewer', type=Path, default='build/room_demo/chupa-room')
    parser.add_argument('--capture', type=Path)
    args = parser.parse_args()
    try:
        run(args.root, args.viewer, args.capture)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
