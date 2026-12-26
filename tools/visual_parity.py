"""Capture isolated macOS OpenGL references and compare the same views in Chupa."""

import argparse
import hashlib
import json
import math
import os
import shutil
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image

if __package__:
    from . import renderer_gate as gate
else:
    import renderer_gate as gate


class Reference(gate.Game):
    maps: Path

    def data_root(self):
        data = self.folder/'data'
        data.mkdir()
        (data/'maps').mkdir()
        for name in ('ui',self.map):
            shutil.copyfile(self.maps/f'{name}.map',data/'maps'/f'{name}.map')
        return data


def cameras(name):
    for line in Path(__file__).with_name('renderer_gate_views.txt').read_text().splitlines():
        fields = line.split()
        if len(fields)==8 and fields[0]==name and fields[2]=='camera':
            yield f'{name}-{fields[1]}', list(map(float,fields[3:]))


def read_object(path):
    try:
        data = json.loads(path.read_text())
    except (OSError, ValueError) as exc:
        raise ValueError(f'cannot read JSON: {path}') from exc
    if not isinstance(data, dict):
        raise ValueError(f'expected JSON object: {path}')
    return data


def verify_maps(maps, names):
    manifest = read_object(maps.parent/'manifest.json')
    for name in sorted({'ui', *names}):
        if not name.isascii() or not name.isalnum():
            raise ValueError(f'invalid map name: {name}')
        filename = f'{name}.map'
        record = manifest.get(filename)
        if not isinstance(record, dict) or not record.get('sha256'):
            raise ValueError(f'no manifest checksum for {filename}')
        digest = hashlib.sha256()
        with (maps/filename).open('rb') as stream:
            for chunk in iter(lambda: stream.read(1024*1024), b''):
                digest.update(chunk)
        if digest.hexdigest() != record['sha256']:
            raise ValueError(f'checksum mismatch: {filename}')


def capture(args):
    maps = args.maps.resolve()
    verify_maps(maps, args.names)
    for name in args.names:
        views = list(cameras(name))
        if not name.isalnum() or not views:
            raise ValueError(f'no fixed cameras for {name}')
        folder = args.output/name
        game = Reference(args.binary.resolve(),name,'gl',folder,'960x540',gate.DEFAULT_TICK,{},None,None,None)
        game.maps = maps
        with game:
            log = (folder/'out.log').read_text(errors='replace')
            if game.backend() != 'OpenGL' or ': OpenGL 4.' not in log or 'Native macOS Metal' in log:
                raise RuntimeError('reference log does not confirm macOS OpenGL')
            game.command('(show_hud 0)')
            game.command('(show_hud_help_text 0)')
            for i,(key,pose) in enumerate(views):
                for where in ('saves','data'):
                    (folder/where/'camera.txt').write_text(gate.camera_text(*pose))
                game.command('debug_camera_load',wait=1)
                shutil.copyfile(game.shoot(f'view{i}'),args.output/f'{key}.png')
                (args.output/f'{key}.json').write_text(json.dumps(pose))
                print(key,pose,flush=True)


def check_budgets(results, budgets):
    failed = []
    for key, result in results.items():
        limit = budgets.get(key)
        if type(limit) not in (float, int) or not 0 <= limit <= 255:
            raise ValueError(f'missing or invalid budget: {key}')
        if not result['mae'] <= limit:
            failed.append(f"{key}: {result['mae']:.3f} > {limit}")
    if failed:
        raise SystemExit('visual regressions: ' + '; '.join(failed))


def compare(args):
    results = {}
    views = {key:name for name in args.names for key,_ in cameras(name)}
    if set(views.values()) != set(args.names):
        raise ValueError('missing fixed camera views')
    overview = Image.new('RGB',(1056,198*max(1,len(views))))
    for row,(key,name) in enumerate(sorted(views.items())):
        path = args.reference/f'{key}.json'
        try:
            x,y,z,yaw,pitch = json.loads(path.read_text())
        except (OSError,ValueError,TypeError) as exc:
            raise ValueError(f'invalid camera file: {path}') from exc
        # Port FOV is horizontal at 4:3. Engine space swaps X/Y and uses meters.
        camera = [y*3.048,x*3.048,z*3.048,math.radians(90-yaw),math.radians(pitch),
                  2*math.atan(math.tan(math.radians(gate.FIELD_OF_VIEW/2))*.75)]
        raw = args.output/f'{key}.bmp'
        raw.unlink(missing_ok=True)
        env = dict(os.environ,CHUPA_CAPTURE=str(raw),CHUPA_CAMERA=' '.join(map(str,camera)))
        subprocess.run([args.viewer,'--glb-smoke',args.levels/f'{name}-00.glb'],env=env,check=True)
        ref = Image.open(path.with_suffix('.png')).convert('RGB')
        frame = Image.open(raw).convert('RGB')
        if abs(frame.width/frame.height-ref.width/ref.height)>.001:
            raise ValueError('capture aspect mismatch')
        frame = frame.resize(ref.size,Image.Resampling.LANCZOS)
        a,b = (np.asarray(im,dtype=float) for im in (ref,frame))
        diff = np.abs(a-b)
        results[key] = {'mae':float(diff.mean()),'reference':a.mean((0,1)).tolist(),'viewer':b.mean((0,1)).tolist()}
        sheet = Image.new('RGB',(ref.width*3,ref.height))
        for i,im in enumerate((ref,frame,Image.fromarray(diff.astype('uint8')))):
            sheet.paste(im,(ref.width*i,0))
        sheet.save(args.output/f'{key}.png')
        overview.paste(sheet.resize((1056,198),Image.Resampling.LANCZOS),(0,row*198))
        print(key,results[key],flush=True)
    if not results:
        raise ValueError('no reference views')
    overview.save(args.output/'overview.png')
    (args.output/'metrics.json').write_text(json.dumps(results,indent=2))
    scores = [v['mae'] for v in results.values()]
    print(f'{len(scores)} views: mean RGB error {np.mean(scores):.3f}, worst {max(scores):.3f}')
    if args.budgets:
        check_budgets(results, read_object(args.budgets))
    if args.max_mae is not None and max(scores)>args.max_mae:
        raise SystemExit('per-view MAE budget exceeded')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    p.add_argument('--reference',type=Path)
    p.add_argument('--maps',type=Path,default=Path('build/halo-assets/v3/source'))
    p.add_argument('--binary',type=Path,default=Path('build/macos/chupathingy'))
    p.add_argument('--levels',type=Path,default=Path('build/halo-assets/world-09/levels'))
    p.add_argument('--budgets',type=Path,help='JSON object mapping each camera key to its maximum RGB MAE')
    p.add_argument('--max-mae',type=float,help='fail comparison if any RGB MAE exceeds this value (0–255)')
    p.add_argument('--viewer',type=Path,default=os.getenv('CHUPA_GLB_VIEWER'))
    p.add_argument('--names',nargs='+',default=['bloodgulch','damnation','chillout'])
    args = p.parse_args()
    if args.reference and not args.viewer:
        p.error("comparison requires --viewer or CHUPA_GLB_VIEWER")
    if len(set(args.names)) != len(args.names):
        p.error('duplicate map')
    if (args.max_mae is not None or args.budgets) and not args.reference:
        p.error('budgets require --reference')
    if args.max_mae is not None and not 0 <= args.max_mae <= 255:
        p.error('invalid MAE budget')
    args.output = args.output.resolve()
    args.output.mkdir(parents=True)
    (compare if args.reference else capture)(args)
