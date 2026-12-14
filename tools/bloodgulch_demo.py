"""Launch the native collision check and Chupa viewer on a converted Blood Gulch directory."""
import argparse
import json
import math
import os
import subprocess
from pathlib import Path

from world_catalog import resource

WORLD = 'world/bloodgulch.map'


def run(root, probe, viewer, capture):
    root = root.resolve(strict=True)
    probe, viewer = probe.resolve(strict=True), viewer.resolve(strict=True)
    if any(root.glob('*.map')) or (root / 'source').exists():
        raise ValueError('use a converted directory without source maps')
    # Red canyon view from renderer_gate_views.txt, in source world units.
    x, y, z, yaw, pitch = 96, -150, 3, 126, 2
    subprocess.run([probe, '.', WORLD, str(x), str(y), str(z)], cwd=root, check=True)
    try:
        catalog = json.loads((root / 'catalog.json').read_bytes())
        section, = catalog['worlds'][WORLD]
        asset = catalog['assets'][section['geometry']]
    except (OSError, ValueError, KeyError, TypeError) as exc:
        raise ValueError(f'cannot resolve Blood Gulch geometry in {root}') from exc
    geometry = resource(root, asset['file'], 'glb')
    if capture is None:
        subprocess.run([viewer, '--glb', geometry], cwd=root, check=True)
        return
    capture = capture.resolve()
    if capture.suffix.lower() != '.bmp':
        raise ValueError('capture must be a .bmp path')
    capture.parent.mkdir(parents=True, exist_ok=True)
    camera = [y*3.048, x*3.048, z*3.048, math.radians(90-yaw), math.radians(pitch),
              2*math.atan(math.tan(math.radians(35))*.75)]
    env = dict(os.environ, CHUPA_CAPTURE=str(capture), CHUPA_CAMERA=' '.join(map(str, camera)))
    subprocess.run([viewer, '--glb-smoke', geometry], cwd=root, env=env, check=True)
    print(f'Blood Gulch capture: {capture}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=os.environ.get('CHUPA_BLOODGULCH', 'build/bg-demo/standalone'))
    parser.add_argument('--probe', type=Path, default='build/native_world/chupa-world')
    parser.add_argument('--viewer', type=Path, default='build/room_demo/chupa-room')
    parser.add_argument('--capture', type=Path)
    args = parser.parse_args()
    try:
        run(args.root, args.probe, args.viewer, args.capture)
    except (OSError, KeyError, ValueError, TypeError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
