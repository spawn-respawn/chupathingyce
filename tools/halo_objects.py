"""Export Xbox v5 named object fields, tag dependencies and node-local collision BSPs."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

if __package__:
    from . import halo_collision, halo_maps, halo_visuals, world_catalog
else:
    import halo_collision
    import halo_maps
    import halo_visuals
    import world_catalog


def identity(kind, path):
    return f'tag/{world_catalog.key(kind)}/{world_catalog.key(path)}'


def links(value, tags, dependencies):
    if isinstance(value, list):
        return [links(v, tags, dependencies) for v in value]
    if not isinstance(value, dict):
        return value
    if value.keys() == {'type', 'path'}:
        ref = identity(value['type'], value['path'])
        dependencies.add(ref)
        return {'asset': ref}
    result = {}
    for name, child in value.items():
        if name == 'tag_index' and isinstance(child, int):
            slot = child & 0xffff
            if slot == 0xffff:
                result['tag'] = None
                continue
            if slot >= len(tags):
                raise ValueError('invalid predicted resource reference')
            kind, path, _ = tags[slot]
            name, child = 'tag', {'type': kind, 'path': path}
        result[name] = links(child, tags, dependencies)
    return result


def hulls(cache, offset, fields, output, resources):
    materials = b''.join(struct.pack('<h', m['material_type']['value']) for m in fields['materials'])
    nodes = cache.array(offset + 652, 64)
    for record, node in zip(nodes, fields['nodes'], strict=True):
        node['bsps'] = []
        for bsp in cache.array(record + 52, 96):
            data = halo_collision.encode(cache.data, cache.array, bsp, materials)
            digest = hashlib.sha256(data).hexdigest()
            filename = digest + '.cbsp'
            if digest not in resources:
                with (output / filename).open('xb') as stream:
                    stream.write(data)
                resources[digest] = {'file': filename, 'size': len(data)}
            node['bsps'].append({'sha256': digest})


def export(source, output):
    packed = source.read_bytes()
    cache = halo_maps.Cache(packed)
    decoder = halo_visuals.Visuals(cache)
    output.mkdir(parents=True)
    objects, resources = {}, {}
    for kind, path, offset in cache.tags:
        if kind not in halo_visuals.OBJECTS:
            continue
        key = identity(kind, path)
        if key in objects:
            raise ValueError(f'duplicate object: {key}')
        fields = decoder.parameters(decoder.parse(kind, offset), {})
        if kind == 'coll':
            hulls(cache, offset, fields, output, resources)
        dependencies = set()
        fields = links(fields, cache.tags, dependencies)
        objects[key] = {'type': kind, 'path': path, 'fields': fields, 'dependencies': sorted(dependencies)}
    catalog = {'version': 1, 'source_sha256': hashlib.sha256(packed).hexdigest(),
               'objects': objects, 'hulls': resources}
    (output / 'objects.json').write_text(json.dumps(catalog, sort_keys=True, allow_nan=False, indent=2) + '\n',
                                         encoding='utf-8')
    return catalog


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    try:
        result = export(args.source, args.output)
    except (OSError, ValueError, IndexError, struct.error) as exc:
        parser.error(str(exc))
    print(f"{len(result['objects'])} definitions, {len(result['hulls'])} distinct collision BSPs")
