"""Copy stock Xbox Halo maps and export a separate content-addressed asset library."""
import argparse
import hashlib
import json
import re
import shutil
import struct
import zlib
from collections import Counter
from pathlib import Path
from types import SimpleNamespace

if __package__:
    from . import halo_glb as glb
    from . import halo_visuals as visuals
else:
    import halo_glb as glb
    import halo_visuals as visuals


class Cache:
    def __init__(self, packed):
        if packed[:8] != b'daeh\x05\0\0\0' or packed[2044:2048] != b'toof':
            raise ValueError('expected an Xbox v5 map')
        size, _, offset = struct.unpack_from('<III', packed, 8)
        if not 2048 < size <= 512 * 1024**2:
            raise ValueError('invalid cache size')
        if len(packed) == size:
            self.data = packed
        else:
            inflater = zlib.decompressobj()
            self.data = packed[:2048] + inflater.decompress(packed[2048:], size - 2048 + 1)
            if not inflater.eof or len(self.data) != size:
                raise ValueError('invalid compressed payload')
        if self.data[offset+32:offset+36] != b'sgat':
            raise ValueError('missing Xbox tag index')
        self.base = self.u32(offset) - offset - 36
        self.tags = []
        for p in self.block(offset+36, self.u32(offset+12), 32):
            kind = self.data[p:p+4][::-1].decode('ascii')
            name = self.name(self.ptr(p+16), 1024)
            self.tags.append((kind, name, self.u32(p+20) - self.base))

    def name(self, start, limit=32):
        if not 0 <= start < len(self.data):
            raise ValueError('invalid name offset')
        return self.data[start:start+limit].split(b'\0', 1)[0].decode('latin1')

    def u32(self, p):
        if p < 0:
            raise ValueError('negative offset')
        return struct.unpack_from('<I', self.data, p)[0]

    def ptr(self, p):
        offset = self.u32(p) - self.base
        if not 0 <= offset < len(self.data):
            raise ValueError('pointer outside cache')
        return offset

    def block(self, p, count, stride):
        end = p + count * stride
        if p < 0 or count > 65535 or end > len(self.data):
            raise ValueError('invalid array')
        return range(p, end, stride)

    def array(self, p, stride):
        count = self.u32(p)
        return self.block(self.ptr(p+4) if count else 0, count, stride)

    def strings(self, p, encoding):
        result = []
        for item in self.array(p, 20):
            size = self.u32(item)
            start = self.ptr(item+12) if size else 0
            if start + size > len(self.data):
                raise ValueError('invalid string size')
            result.append(self.data[start:start+size].decode(encoding).removesuffix('\0'))
        return json.dumps(result, ensure_ascii=False, indent=2).encode()

    def material(self, out, shader, resources):
        index = self.u32(shader+12) & 65535
        kind, name, _ = self.tags[index]
        if index not in resources:
            raise ValueError(f'unavailable shader {kind}')
        params, png = resources[index]
        if png:
            mat = glb.textured_material(out, name, png.read_bytes())
        else:
            mat = out.add('materials', {'name': name, 'doubleSided': True,
                                        'pbrMetallicRoughness': {'metallicFactor': 0}})
        entry = out.doc['materials'][mat]
        entry['extras'] = {'halo': params}
        if kind == 'sgla':
            entry['pbrMetallicRoughness']['roughnessFactor'] = 0.1
        return mat, params['scale']

    def model(self, p, textures, warnings):
        out = glb.Glb()
        nodes = []
        for joint in self.array(p+184, 156):
            parent, *trs = struct.unpack_from('<h2x7f', self.data, joint+36)
            nodes.append(SimpleNamespace(name=self.name(joint), parent_node=parent,
                                         translation=trs[:3], rotation=trs[3:]))
        glb.skeleton(out, nodes)
        scale = struct.unpack_from('<2f', self.data, p+48)
        geometries = self.array(p+208, 48)
        shaders = self.array(p+220, 32)
        materials = {}
        primitives = out.doc['meshes'][0]['primitives']
        for region in self.array(p+196, 76):
            perm = self.array(region+64, 88)[0]
            lods = struct.unpack_from('<5h', self.data, perm+64)
            geometry = next((i for i in reversed(lods) if i >= 0), None)
            if geometry is None:
                continue
            for part in self.array(geometries[geometry]+36, 104):
                slot = struct.unpack_from('<H', self.data, part+4)[0]
                if slot not in materials:
                    shader = shaders[slot]
                    try:
                        materials[slot] = self.material(out, shader, textures)
                    except ValueError as exc:
                        _, name, _ = self.tags[self.u32(shader+12) & 65535]
                        warnings.append(f'{name}: {exc}')
                        fallback = {'name': name, 'doubleSided': True,
                                    'pbrMetallicRoughness': {'metallicFactor': 0}}
                        materials[slot] = out.add('materials', fallback), (1, 1)
                mat, uv = materials[slot]
                # Xbox runtime buffers point to descriptors, then the actual data.
                first = self.ptr(self.ptr(part+100)+4)
                verts = self.block(first, self.u32(part+88), 32)
                records = struct.iter_unpack('<3f3I2h2bh', self.data[first:verts.stop])
                start = self.ptr(self.ptr(part+80)+4)
                strip = self.block(start, self.u32(part+72)+2, 2)
                indices = struct.unpack_from(f'<{len(strip)}h', self.data, start)
                factors = [(a or 1)*(b or 1) for a,b in zip(scale, uv, strict=True)]
                item = glb.mesh_part(out, glb.compressed_vertices(records), indices, len(nodes), mat, factors)
                item['extras'] = {'region': self.name(region), 'permutation': self.name(perm)}
                primitives.append(item)
        if not primitives:
            raise ValueError('empty model')
        return out.finish()


def store(root, data, ext):
    digest = hashlib.sha256(data).hexdigest()
    path = root / 'objects' / digest[:2] / (digest + ext)
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open('xb') as stream:
            stream.write(data)
    return path


def process(cache, root, *, ktx2=False, bc1=False):
    rows = [{'type': kind, 'path': name} for kind, name, _ in cache.tags]
    decoder = visuals.Visuals(cache)
    textures = {}
    shaders = {}

    def save_png(data):
        return store(root, data, '.png').relative_to(root).as_posix()

    # Resolve dependencies in order; the index itself retains cache ordering.
    for kind in ('bitm', *visuals.SHADERS, 'mode', 'antr', 'ustr', 'str#'):
        for i, (cls, _, p) in enumerate(cache.tags):
            if cls != kind:
                continue
            row = rows[i]
            try:
                if kind == 'bitm':
                    images = decoder.bitmap(p, save_png)
                    if ktx2:
                        for image, record in zip(images, cache.array(p+96, 48), strict=True):
                            if image['type'] == 'volume':
                                continue
                            try:
                                payload = decoder.ktx2(record)
                            except (ValueError, struct.error, OSError) as exc:
                                image['ktx2_error'] = str(exc)
                            else:
                                image['ktx2'] = store(root, payload, '.ktx2').relative_to(root).as_posix()
                                if bc1 and image['type'] == '2d' and image['format'] == 14:
                                    blocks = decoder.ktx2(record, bc1=True)
                                    image['bc1'] = store(root, blocks, '.ktx2').relative_to(root).as_posix()
                    textures[i] = row['images'] = images
                    row['file'] = images[0]['files'][0]
                    continue
                if kind in visuals.SHADERS:
                    params = decoder.shader(kind, p, textures)
                    data, ext = visuals.encode(params), '.json'
                    shaders[i] = params, root / params['preview'] if params['preview'] else None
                elif kind == 'mode':
                    warnings = []
                    data, ext = cache.model(p, shaders, warnings), '.glb'
                    if warnings:
                        row['fallbacks'] = warnings
                elif kind == 'antr':
                    block = decoder.parse('antr', p)
                    row['clips'] = len(block.animations.STEPTREE)
                    data, ext = visuals.library(block), '.glb'
                else:
                    data, ext = cache.strings(p, 'utf-16-le' if kind == 'ustr' else 'latin1'), '.json'
            except (ValueError, IndexError, struct.error, OverflowError, ZeroDivisionError) as exc:
                row['error'] = f'{type(exc).__name__}: {exc}'
                continue
            path = store(root, data, ext)
            row['file'] = path.relative_to(root).as_posix()
    return rows


def editable_rows(rows):
    for row in rows:
        if 'images' not in row:
            yield row
            continue
        for i, image in enumerate(row['images']):
            for j, file in enumerate(image['files']):
                suffix = '' if not i and not j else f'__{i:03d}_{image["type"]}_{j:03d}'
                yield {'type': 'bitm', 'path': row['path'] + suffix, 'file': file}


def browse(root):
    """Create independent, editable copies, one per distinct path and content."""
    dest = root / 'editable'
    dest.mkdir()
    seen = set()
    for index in sorted(root.glob('*.map.json')):
        try:
            rows = json.loads(index.read_text(encoding='utf-8'))
        except (OSError, ValueError) as exc:
            raise ValueError(f'cannot read map index: {index}') from exc
        for row in editable_rows(rows):
            if 'file' not in row:
                continue
            key = row['type'], row['path'], row['file']
            if key in seen:
                continue
            seen.add(key)
            if not re.fullmatch(r'objects/[0-9a-f]{2}/[0-9a-f]{64}\.(png|json|glb)', row['file']):
                raise ValueError('invalid object path')
            obj = root / row['file']
            parts = [re.sub(r'[^a-zA-Z0-9 _-]', '_', part) or '_'
                     for part in row['path'].split('\\')]
            group = {'antr': 'animations', **dict.fromkeys(visuals.SHADERS, 'shaders')}
            folder = dest / group.get(row['type'], obj.suffix[1:]) / Path(*parts[:-1])
            folder.mkdir(parents=True, exist_ok=True)
            path = folder / (parts[-1] + obj.suffix)
            if path.exists():
                path = folder / (parts[-1] + '-' + obj.name)
                if path.exists() and path.read_bytes() == obj.read_bytes():
                    continue
            with obj.open('rb') as src, path.open('xb') as target:
                shutil.copyfileobj(src, target)


def export(source, output, *, names=None, ktx2=False, bc1=False):
    source, output = source.resolve(strict=True), output.resolve()
    if output == source or source in output.parents:
        raise ValueError('output must be outside source')
    maps = sorted(p for p in source.glob('*.map') if p.is_file() and not p.is_symlink())
    if names:
        maps = [p for p in maps if p.stem in names]
        if {p.stem for p in maps} != set(names):
            raise ValueError('unknown map name')
    if not maps:
        raise ValueError('no maps found')
    output.mkdir(parents=True, exist_ok=False)
    copies = output / 'source'
    copies.mkdir()
    summary = {}
    for path in maps:
        copy = copies / path.name
        shutil.copyfile(path, copy)
        packed = copy.read_bytes()
        digest = hashlib.sha256(packed).hexdigest()
        if digest != hashlib.sha256(path.read_bytes()).hexdigest():
            raise OSError(f'copy verification failed: {path.name}')
        rows = process(Cache(packed), output, ktx2=ktx2 or bc1, bc1=bc1)
        index = path.name + '.json'
        (output / index).write_text(json.dumps(rows, indent=2), encoding='utf-8')
        counts = Counter(row['type'] for row in rows if 'file' in row)
        summary[path.name] = {'sha256': digest, 'index': index, 'converted': counts,
                              'inventory': Counter(row['type'] for row in rows)}
        if ktx2 or bc1:
            images = [image for row in rows for image in row.get('images', [])]
            # Count logical chains, not deduplicated files. Only 2D DXT can
            # bypass the current reflection atlas transform without changes.
            raw = blocks = candidates = 0
            for image in images:
                if image.get('ktx2') and image['type'] == '2d' and image['format'] in (14, 15, 16):
                    candidates += 1
                    with (output / image['ktx2']).open('rb') as stream:
                        levels = struct.unpack_from('<I', stream.read(44), 40)[0]
                    for level in range(levels):
                        w = max(1, image['width'] >> level)
                        h = max(1, image['height'] >> level)
                        raw += w*h*4
                        blocks += visuals.bitmap_bytes(w, h, image['format'])
            summary[path.name]['ktx2'] = {
                'images': len(images), 'converted': sum('ktx2' in image for image in images),
                'bc2dCandidates': candidates, 'candidateRgbaBytes': raw, 'estimatedBcBytes': blocks,
            }
        print(path.name, len(rows), dict(counts), flush=True)
    (output / 'manifest.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('maps', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--editable', action='store_true', help='also create named, editable copies')
    parser.add_argument('--names', nargs='+', help='map basenames without .map')
    parser.add_argument('--ktx2', action='store_true', help='also export authored 2D and cube mip chains')
    parser.add_argument('--bc1', action='store_true', help='also retain 2D DXT1 blocks alongside RGBA KTX2')
    args = parser.parse_args()
    export(args.maps, args.output, names=args.names, ktx2=args.ktx2, bc1=args.bc1)
    if args.editable:
        browse(args.output)
