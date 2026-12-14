"""Load one converted world's section resources without the export index or source."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

if __package__:
    from . import halo_collision, world_catalog
else:
    import halo_collision
    import world_catalog


def fetch(root, assets, ref, kind):
    entry = assets.get(ref)
    if not entry or entry.get('kind') != kind:
        raise ValueError(f'unresolved {kind}: {ref}')
    path = world_catalog.resource(root, entry.get('file'), kind)
    data = path.read_bytes()
    if len(data) != entry.get('size') or hashlib.sha256(data).hexdigest() != entry.get('sha256'):
        raise ValueError(f'checksum mismatch: {ref}')
    if kind == 'glb':
        if data[:12] != struct.pack('<4sII', b'glTF', 2, len(data)):
            raise ValueError(f'invalid GLB header: {ref}')
        return data
    if kind == 'json':
        try:
            return json.loads(data)
        except ValueError as exc:
            raise ValueError(f'invalid object definitions: {ref}') from exc
    if kind == 'spawn':
        if not data or len(data) % 28:
            raise ValueError('invalid spawn records')
        return list(struct.iter_unpack('<4f6h', data))
    tables = halo_collision.read(data)
    shaders = entry.get('shaders')
    if not isinstance(shaders, list) or len(shaders) * 2 != len(tables['materials']):
        raise ValueError(f'invalid material bindings: {ref}')
    return {'tables': tables, 'shaders': shaders}


def load(root, world):
    try:
        catalog = json.loads((root / 'catalog.json').read_bytes())
        if catalog['version'] != 1:
            raise ValueError('unsupported world catalog')
        sections = catalog['worlds'][world]
        assets = catalog['assets']
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError(f'cannot resolve {world}: {exc}') from exc

    result = {}
    try:
        if not isinstance(sections, list) or not sections:
            raise ValueError('expected world sections')
        for section in sections:
            name = section['id']
            geometry = section['geometry']
            collision = section['collision']
            if name in result or not name.startswith(world + '/section/'):
                raise ValueError(f'invalid section ID: {name}')
            if geometry is not None and geometry != name + '/geometry':
                raise ValueError(f'invalid geometry binding: {name}')
            if not isinstance(collision, list) or any(
                ref != f'{name}/collision/{i}' for i, ref in enumerate(collision)
            ):
                raise ValueError(f'invalid collision list: {name}')
            objects = section.get('objects')
            if objects is not None and objects != name + '/objects':
                raise ValueError('invalid object binding')
            starts = section.get('spawns')
            if starts is not None and starts != name + '/spawns':
                raise ValueError('invalid spawn binding')
            result[name] = {
                'objects': None if objects is None else fetch(root, assets, objects, 'json'),
                'starts': [] if starts is None else fetch(root, assets, starts, 'spawn'),
                'geometry': None if geometry is None else fetch(root, assets, geometry, 'glb'),
                'collision': [fetch(root, assets, ref, 'cbsp') for ref in collision],
            }
    except (KeyError, TypeError, AttributeError) as exc:
        raise ValueError(f'malformed world: {world}') from exc
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('world', help='world ID from catalog.json')
    args = parser.parse_args()
    try:
        loaded = load(args.directory, args.world)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    for section_id, resources in loaded.items():
        size = len(resources['geometry'] or b'')
        print(f"{section_id}: {size} geometry bytes, {len(resources['collision'])} collision blocks")
