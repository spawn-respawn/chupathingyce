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


def read_hulls(data, ref):
    if len(data) < 16 or data[:4] != b'HULL':
        raise ValueError(f'invalid hull catalog: {ref}')
    version, count = struct.unpack_from('<II', data, 4)
    if version != 1:
        raise ValueError(f'invalid hull catalog: {ref}')
    header = 16 + count * 32
    if count > 65535 or header > len(data):
        raise ValueError(f'invalid hull catalog: {ref}')
    cursor = header
    records = []
    for i in range(count):
        tag, node, bsp, size = struct.unpack_from('<4I', data, 16 + i * 32)
        offset, reserved = struct.unpack_from('<2Q', data, 16 + i * 32 + 16)
        if size < 44 or offset != cursor or reserved or cursor + size > len(data):
            raise ValueError(f'invalid hull record: {ref}')
        payload = data[cursor:cursor + size]
        tables = halo_collision.read(payload)
        records.append({'tag': tag, 'node': node, 'bsp': bsp, 'offset': offset,
                        'size': size, 'tables': tables})
        cursor += size
    if cursor != len(data):
        raise ValueError(f'invalid hull catalog: {ref}')
    return records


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
    if kind == 'hulls':
        return read_hulls(data, ref)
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
            hull_ref = section.get('hulls')
            if hull_ref is not None and hull_ref != name + '/hulls':
                raise ValueError('invalid hull binding')
            result[name] = {
                'objects': None if objects is None else fetch(root, assets, objects, 'json'),
                'hulls': None if hull_ref is None else fetch(root, assets, hull_ref, 'hulls'),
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
