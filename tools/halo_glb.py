"""Export loose Halo 1 render tags into a new, independent GLB tree."""
import argparse
import io
import json
import struct
from pathlib import Path
from typing import Any

import numpy as np
from PIL import Image
from reclaimer.hek.defs.bitm import bitm_def
from reclaimer.hek.defs.mod2 import mod2_def
from reclaimer.hek.defs.mode import mode_def
from reclaimer.hek.defs.soso import soso_def
from reclaimer.util.compression import decompress_normal32

MODELS = {'.model': mode_def, '.gbxmodel': mod2_def}
METERS = 3.048  # ten feet per world unit


def y_up(v):
    return [v[0], v[2], -v[1]]


def padded(data, fill=b'\0'):
    return data + fill * (-len(data) % 4)


class Glb:
    def __init__(self):
        self.binary = bytearray()
        self.programs = []
        self.shared_images = {}
        self.ktx2: dict[tuple[str, ...], str] | None = None
        self.ktx2_slots = {}
        self.ktx2_stats = {'ktx2Images': 0, 'ktx2Sources': 0, 'ktx2Cubes': 0, 'ktx2Levels': 0}
        self.doc: dict[str, Any] = {'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': []}],
                        'nodes': [], 'meshes': [{'primitives': []}], 'accessors': [], 'bufferViews': []}

    def add(self, key, item):
        items = self.doc.setdefault(key, [])
        items.append(item)
        return len(items) - 1

    def view(self, data):
        index = self.add('bufferViews', {'buffer': 0, 'byteOffset': len(self.binary), 'byteLength': len(data)})
        self.binary.extend(padded(data))
        return index

    def accessor(self, rows, kind, *, integer=False, bounds=False):
        values = np.asarray(rows, dtype='<u2' if integer else '<f4')
        if not np.isfinite(values).all():
            raise ValueError('nonfinite attribute')
        item = {'bufferView': self.view(values.tobytes()), 'type': kind,
                    'componentType': 5123 if integer else 5126, 'count': len(values)}
        if bounds:
            item.update(min=values.min(axis=0).tolist(), max=values.max(axis=0).tolist())
        return self.add('accessors', item)

    def finish(self):
        if self.programs:
            values = np.asarray(self.programs, dtype='<f4')
            if values.shape != (len(self.programs),452) or not np.isfinite(values).all():
                raise ValueError('invalid surface program')
            view = self.view(values.tobytes())
            self.doc['bufferViews'][view]['name'] = 'CHUPA_programs_1'
        self.doc['buffers'] = [{'byteLength': len(self.binary)}]
        body = padded(json.dumps(self.doc, allow_nan=False, separators=(',', ':')).encode(), b' ')
        return (struct.pack('<4sIII4s', b'glTF', 2, 28 + len(body) + len(self.binary),
                            len(body), b'JSON')
                + body + struct.pack('<I4s', len(self.binary), b'BIN\0') + self.binary)


def skeleton(out, nodes):
    roots = out.doc['scenes'][0]['nodes']
    local = []
    for node in nodes:
        q = np.array([*y_up(node.rotation), node.rotation[3]], dtype=float)
        if not np.isfinite(q).all() or np.linalg.norm(q) == 0:
            raise ValueError('invalid joint rotation')
        q /= np.linalg.norm(q)
        x, y, z, w = q
        cross = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
        matrix = np.eye(4)
        matrix[:3, :3] += 2 * (w * cross + cross @ cross)
        matrix[:3, 3] = np.array(y_up(node.translation)) * METERS
        local.append(matrix)
        out.add('nodes', {'name': node.name, 'rotation': q.tolist(), 'translation': matrix[:3, 3].tolist()})
    inverse = []
    for i, node in enumerate(nodes):
        parent = node.parent_node
        if parent == -1:
            roots.append(i)
        elif 0 <= parent < len(nodes):
            out.doc['nodes'][parent].setdefault('children', []).append(i)
        else:
            raise ValueError('invalid parent')
        world = local[i]
        seen = {i}
        while parent != -1:
            if parent in seen or not 0 <= parent < len(nodes):
                raise ValueError('invalid joint hierarchy')
            seen.add(parent)
            world = local[parent] @ world
            parent = nodes[parent].parent_node
        inverse.append(np.linalg.inv(world).T)
    mesh = {'mesh': 0}
    if nodes:
        if len(roots) != 1:
            raise ValueError('expected one skeleton root')
        mesh['skin'] = out.add('skins', {'joints': list(range(len(nodes))),
                                            'inverseBindMatrices': out.accessor(inverse, 'MAT4')})
    roots.append(out.add('nodes', mesh))


def bitmap_png(path):
    tag: Any = bitm_def.build(filepath=path)
    if tag.bitmap_count() != 1 or tag.bitmap_type() != 0 or tag.swizzled():
        raise ValueError(f'expected one linear 2D bitmap: {path}')
    b = tag.data.tagdata.bitmaps.STEPTREE[0]
    fmt = b.format.enum_name
    size = b.width, b.height
    if min(size) <= 0 or max(size) > 8192 or b.pixels_offset < 0:
        raise ValueError('invalid bitmap dimensions or offset')
    raw = tag.data.tagdata.processed_pixel_data.data[b.pixels_offset:]
    return encode_png(fmt, size, raw, opaque=True)


def decode_image(fmt, size, raw):
    bcn = {'dxt1': 1, 'dxt3': 2, 'dxt5': 3}
    if fmt in bcn:
        image = Image.frombytes('RGBA', size, bytes(raw), 'bcn', (bcn[fmt], fmt.upper()))
    elif fmt in ('a8r8g8b8', 'x8r8g8b8'):
        image = Image.frombytes('RGBA', size, bytes(raw), 'raw', 'BGRA')
    else:
        raise ValueError(f'unsupported bitmap format: {fmt}')
    return image


def encode_png(fmt, size, raw, *, opaque=False):
    image = decode_image(fmt, size, raw)
    png = io.BytesIO()
    if opaque or fmt == 'x8r8g8b8':
        image = image.convert('RGB')
    image.save(png, 'PNG', compress_level=2)
    return png.getvalue()


def dependency(files, ref, extension):
    key = ref.filepath.replace('\\', '/').casefold() + extension
    if key not in files:
        raise ValueError(f'missing dependency: {key}')
    return files[key]


def material(out, files, ref):
    if ref.tag_class.enum_name != 'shader_model':
        raise ValueError(f'unsupported shader: {ref.tag_class.enum_name}')
    shader = soso_def.build(filepath=dependency(files, ref, '.shader_model'))
    maps = shader.data.tagdata.soso_attrs.maps
    bitmap = dependency(files, maps.diffuse_map, '.bitmap')
    index = textured_material(out, ref.filepath, bitmap_png(bitmap))
    return index, (maps.map_u_scale or 1, maps.map_v_scale or 1)


def textured_material(out, name, png):
    image = out.add('images', {'mimeType': 'image/png', 'bufferView': out.view(png)})
    texture = out.add('textures', {'source': image})
    pbr = {'metallicFactor': 0, 'roughnessFactor': 1, 'baseColorTexture': {'index': texture}}
    return out.add('materials', {'name': name, 'pbrMetallicRoughness': pbr, 'doubleSided': True})


def triangles(strip, count):
    if any(i < -1 or i >= count for i in strip):
        raise ValueError('index outside part')
    result = []
    for i in range(len(strip) - 2):
        a, b, c = strip[i:i+3]
        if min(a, b, c) >= 0 and len({a, b, c}) == 3:
            result.extend((a, b, c) if i % 2 else (a, c, b))
    return result


def vertices(part):
    if part.uncompressed_vertices.STEPTREE:
        for v in part.uncompressed_vertices.STEPTREE:
            yield v[:3], v[3:6], v[12:14], v[14:16], v[16:18]
    else:
        yield from compressed_vertices(part.compressed_vertices.STEPTREE)


def compressed_vertices(records):
    for v in records:
        weight = v[10] / 32767
        yield (v[:3], decompress_normal32(v[3]), (v[6]/32767, v[7]/32767),
               (v[8]//3, v[9]//3), (weight, 1-weight))


def primitive(out, part, model, mat, scale):
    local = getattr(part, 'local_node_count', 0) if part.flags.data & 2 else 0
    strip = [i for triple in part.triangles.STEPTREE for i in triple]
    scale = (scale[0] * (model.base_map_u_scale or 1), scale[1] * (model.base_map_v_scale or 1))
    return mesh_part(out, vertices(part), strip, len(model.nodes.STEPTREE), mat, scale,
                     part.local_nodes[:local] if local else ())


def mesh_part(out, records, strip, node_count, mat, scale, local=()):
    pos, normals, uv, joints, weights = [], [], [], [], []
    for point, normal, tex, ids, influence in records:
        pos.append(np.array(y_up(point)) * METERS)
        n = np.array(y_up(normal))
        if not np.linalg.norm(n):
            raise ValueError('zero normal')
        normals.append(n / np.linalg.norm(n))
        uv.append([tex[0] * scale[0], tex[1] * scale[1]])
        if node_count:
            pair = [0, 0, 0, 0]
            total = sum(influence)
            if total <= 0 or min(influence) < 0:
                raise ValueError('invalid skin weights')
            for k, joint in enumerate(ids):
                if not influence[k]:
                    continue
                if local:
                    if not 0 <= joint < len(local):
                        raise ValueError('invalid local joint')
                    joint = local[joint]
                if not 0 <= joint < node_count:
                    raise ValueError('invalid joint')
                pair[k] = joint
            joints.append(pair)
            weights.append([influence[0]/total, influence[1]/total, 0, 0])
    indices = triangles(strip, len(pos))
    if not indices:
        raise ValueError('empty triangle strip')
    attrs = {'POSITION': out.accessor(pos, 'VEC3', bounds=True), 'NORMAL': out.accessor(normals, 'VEC3'),
                 'TEXCOORD_0': out.accessor(uv, 'VEC2')}
    if joints:
        attrs.update(JOINTS_0=out.accessor(joints, 'VEC4', integer=True), WEIGHTS_0=out.accessor(weights, 'VEC4'))
    return {'attributes': attrs, 'indices': out.accessor(indices, 'SCALAR', integer=True), 'material': mat}


def convert(path, files):
    model = MODELS[path.suffix.lower()].build(filepath=path).data.tagdata
    out = Glb()
    skeleton(out, model.nodes.STEPTREE)
    materials = {}
    primitives = out.doc['meshes'][0]['primitives']
    for region in model.regions.STEPTREE:
        perm = region.permutations.STEPTREE[0]
        geometry = next((getattr(perm, lod + '_geometry_block') for lod in
                         ('superhigh', 'high', 'medium', 'low', 'superlow')
                         if getattr(perm, lod + '_geometry_block') >= 0), None)
        if geometry is None:
            continue
        for part in model.geometries.STEPTREE[geometry].parts.STEPTREE:
            index = part.shader_index
            if index < 0:
                raise ValueError('missing shader')
            if index not in materials:
                materials[index] = material(out, files, model.shaders.STEPTREE[index].shader)
            item = primitive(out, part, model, *materials[index])
            item['extras'] = {'region': region.name, 'permutation': perm.name}
            primitives.append(item)
    if not primitives:
        raise ValueError('no renderable regions')
    return out.finish()


def export(root, output):
    root, output = root.resolve(strict=True), output.resolve()
    if not root.is_dir() or root == output or root in output.parents:
        raise ValueError('use a separate output tree outside the tags directory')
    files = {}
    for path in sorted(root.rglob('*')):
        if path.is_symlink() or not path.is_file():
            continue
        key = path.relative_to(root).as_posix().casefold()
        if key in files:
            raise ValueError(f'ambiguous tag path: {key}')
        files[key] = path
    output.mkdir(parents=True, exist_ok=False)
    manifest = {}
    for path in files.values():
        if path.suffix.lower() not in MODELS:
            continue
        source = path.relative_to(root).as_posix()
        target = source + '.glb'  # distinguish same-stem .model and .gbxmodel
        try:
            data = convert(path, files)
        except Exception as exc:  # noqa: BLE001 - isolate third-party parser failures per asset
            manifest[source] = {'error': f'{type(exc).__name__}: {exc}'}
            continue
        dest = output / target
        dest.parent.mkdir(parents=True, exist_ok=True)
        with dest.open('xb') as stream:
            stream.write(data)
        manifest[source] = {'glb': target}
    (output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tags', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = export(args.tags, args.output)
    count = sum('glb' in item for item in result.values())
    print(f'{count}/{len(result)} models converted; see {args.output / "manifest.json"}')
    raise SystemExit(0 if count and count == len(result) else 1)
