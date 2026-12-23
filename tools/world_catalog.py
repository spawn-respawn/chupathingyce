"""Build a portable world catalog from an exported section index."""
import argparse
import hashlib
import json
from pathlib import Path
from urllib.parse import quote


def key(name):
    # Escape separators after canonicalizing tag paths, so IDs are unambiguous.
    value = name.replace('\\', '/').lower()
    if not value:
        raise ValueError('empty asset name')
    return quote(value, safe='')


def resource(root, name, kind):
    if not isinstance(name, str) or not name or any(c in name for c in '/\\:'):
        raise ValueError('expected a local resource filename')
    path = root / name
    suffix = '.bin' if kind == 'hulls' else '.' + kind
    if path.suffix != suffix or path.is_symlink() or not path.is_file():
        raise ValueError(f'invalid {kind} resource: {name}')
    return path


def build(root, entries):
    worlds, assets = {}, {}

    def register(asset_id, name, kind, checksum=None):
        path = resource(root, name, kind)
        digest = hashlib.sha256()
        with path.open('rb') as stream:
            while chunk := stream.read(1024 * 1024):
                digest.update(chunk)
        if checksum is not None and checksum != digest.hexdigest():
            raise ValueError(f'checksum mismatch: {name}')
        assets[asset_id] = {'file': name, 'kind': kind, 'size': path.stat().st_size,
                            'sha256': digest.hexdigest()}
        return asset_id

    seen = set()
    for entry in entries:
        world = 'world/' + key(entry['map'])
        section = world + '/section/' + key(entry['path'])
        if section in seen:
            raise ValueError(f'duplicate section: {section}')
        seen.add(section)
        bindings = {'id': section, 'geometry': None, 'collision': []}
        worlds.setdefault(world, []).append(bindings)
        if 'objects' in entry:
            bindings['objects'] = register(section + '/objects', entry['objects'], 'json')
        if 'spawns' in entry:
            bindings['spawns'] = register(section + '/spawns', entry['spawns'], 'spawn')
        if 'hulls' in entry:
            bindings['hulls'] = register(section + '/hulls', entry['hulls'], 'hulls')
        if 'file' in entry:
            bindings['geometry'] = register(section + '/geometry', entry['file'], 'glb')
        for i, block in enumerate(entry.get('collision', [])):
            asset_id = register(f'{section}/collision/{i}', block['file'], 'cbsp', block['sha256'])
            assets[asset_id]['shaders'] = block['shaders']
            bindings['collision'].append(asset_id)
    return {'version': 1, 'worlds': worlds, 'assets': assets}


def publish(root, entries):
    data = json.dumps(build(root, entries), indent=2, sort_keys=True, allow_nan=False)
    with (root / 'catalog.json').open('x', encoding='utf-8') as stream:
        stream.write(data + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    directory = parser.parse_args().directory
    try:
        publish(directory, json.loads((directory / 'index.json').read_bytes()))
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        parser.error(f'cannot build catalog: {exc}')
