"""Build editable Blender previews from a completed halo_maps export, never from tags."""
import argparse
import io
import json
import re
import struct
from pathlib import Path

import numpy as np
from PIL import Image

if __package__:
    from . import halo_glb as glb
else:
    import halo_glb as glb


def object_file(root, name):
    if not re.fullmatch(r'objects/[0-9a-f]{2}/[0-9a-f]{64}\.(png|glb)', name):
        raise ValueError('invalid object name')
    return root / name


def load(path):
    data = path.read_bytes()
    length = struct.unpack_from('<I', data, 12)[0]
    out = glb.Glb()
    try:
        out.doc = json.loads(data[20:20+length])
    except ValueError as exc:
        raise ValueError(f'invalid GLB JSON: {path}') from exc
    out.binary = bytearray(data[28+length:])
    return out


def attach(model, library):
    """Join only identical named rigs. A matching basename alone isn't a rig match."""
    if not model.doc.get('skins'):
        return False
    joints = model.doc['skins'][0]['joints']
    nodes = library.doc['nodes']
    if len(joints) != len(nodes):
        return False
    for node, joint in zip(nodes, joints, strict=True):
        bone = model.doc['nodes'][joint]
        if (bone['name'] != node['name'] or
                sorted(bone.get('children', [])) != sorted(joints[i] for i in node.get('children', []))):
            return False
    views = len(model.doc['bufferViews'])
    accessors = len(model.doc['accessors'])
    for view in library.doc['bufferViews']:
        model.add('bufferViews', {**view, 'byteOffset': view['byteOffset'] + len(model.binary)})
    for item in library.doc['accessors']:
        model.add('accessors', {**item, 'bufferView': item['bufferView'] + views})
    model.binary.extend(library.binary)
    for clip in library.doc['animations']:
        for sampler in clip['samplers']:
            sampler['input'] += accessors
            sampler['output'] += accessors
        for channel in clip['channels']:
            target = channel['target']
            target['node'] = joints[target['node']]
        model.add('animations', clip)
    return True


def texture(out, image):
    stream = io.BytesIO()
    image.save(stream, 'PNG', compress_level=2)
    source = out.add('images', {'mimeType': 'image/png', 'bufferView': out.view(stream.getvalue())})
    return {'index': out.add('textures', {'source': source})}


def image(root, ref):
    with Image.open(object_file(root, ref['images'][0]['files'][0])) as source:
        return source.convert('RGBA')


def detail_color(base, detail, maps, masks):
    # A preview bake at base resolution, not a replacement for independent detail UVs.
    u = maps['detail_map_scale'] or 1
    v = u * (maps['detail_map_v_scale'] or 1)
    x = (((np.arange(base.width)+0.5)*u/base.width % 1)*detail.width).astype(int)
    y = (((np.arange(base.height)+0.5)*v/base.height % 1)*detail.height).astype(int)
    rgb = np.asarray(base, dtype=np.float32)[..., :3]
    layer = np.asarray(detail, dtype=np.float32)[y[:, None], x, :3]
    function = maps['detail_function']['name']
    if function == 'double_biased_multiply':
        color = rgb * layer / 127.5
    elif function == 'double_biased_add':
        color = rgb + 2*layer - 255
    else:
        return base
    mask = maps['detail_mask']['name']
    channels = {'reflection_mask': 0, 'self_illumination_mask': 1, 'color_change_mask': 2, 'auxiliary_mask': 3}
    channel = channels.get(mask.removesuffix('_inverse'))
    if channel is not None and masks is not None:
        weight = np.asarray(masks, dtype=np.float32)[..., channel, None]/255
        if mask.endswith('_inverse'):
            weight = 1-weight
        color = rgb + (color-rgb)*weight
    result = Image.fromarray(np.clip(color, 0, 255).astype(np.uint8))
    result.putalpha(base.getchannel('A'))
    return result


def model_shader(root, out, mat, attrs):
    maps = attrs['maps']
    pbr = mat['pbrMetallicRoughness']
    flags = attrs['model_shader']['flags']['enabled']
    if 'alpha_blended_decal' in flags:
        mat['alphaMode'] = 'BLEND'
    elif 'not_alpha_tested' not in flags:
        mat.update(alphaMode='MASK', alphaCutoff=0.5)
    if not maps['diffuse_map']:
        return
    base = image(root, maps['diffuse_map'])
    masks = None
    if maps['multipurpose_map']:
        masks = image(root, maps['multipurpose_map']).resize(base.size)
        # Xbox multipurpose: specular R, emission G, color-change B, auxiliary A.
        specular = masks.getchannel('R')
        if specular.getbbox():
            spec = Image.new('RGBA', base.size, 'white')
            spec.putalpha(specular)
            mat['extensions'] = {'KHR_materials_specular': {'specularTexture': texture(out, spec)}}
            pbr['roughnessFactor'] = 0.42
            out.doc['extensionsUsed'] = ['KHR_materials_specular']
        glow = masks.getchannel('G')
        if glow.getbbox():
            emission = Image.composite(base, Image.new('RGBA', base.size, 'black'), glow)
            mat['emissiveTexture'] = texture(out, emission)
            tint = attrs['self_illumination']['color_upper_bound']
            mat['emissiveFactor'] = [max(0, min(1, tint[k])) for k in 'rgb']
    if maps['detail_map']:
        detail = image(root, maps['detail_map'])
        pbr['baseColorTexture'] = texture(out, detail_color(base, detail, maps, masks))


def shade(root, out):
    for mat in out.doc['materials']:
        params = mat['extras']['halo']
        kind = params['class']
        attrs = params['parameters'][kind + '_attrs']
        pbr = mat['pbrMetallicRoughness']
        if kind == 'soso':
            model_shader(root, out, mat, attrs)
        elif kind == 'senv':
            bump = attrs['bump_properties']['map']
            if bump and bump['images'][0]['format'] == 17:
                mat['normalTexture'] = texture(out, image(root, bump))
        else:
            mat['alphaMode'] = 'BLEND'
            if kind in ('sgla', 'swat'):
                pbr['baseColorFactor'] = [1, 1, 1, 0.35]
                pbr['roughnessFactor'] = 0.1
            if kind in ('smet', 'spla') and 'baseColorTexture' in pbr:
                mat['emissiveTexture'] = pbr['baseColorTexture']
                mat['emissiveFactor'] = [1, 1, 1]


def export(root, *, opaque=False):
    dest = root / ('animated' if opaque else 'previews')
    dest.mkdir()
    catalog = {}
    for index in sorted(root.glob('*.map.json')):
        try:
            rows = json.loads(index.read_bytes())
        except (ValueError, OSError) as exc:
            raise ValueError(f'cannot read map index: {index}') from exc
        animations = {row['path']: row['file'] for row in rows if row['type']=='antr' and 'file' in row}
        for row in rows:
            if row['type'] != 'mode' or 'file' not in row:
                continue
            name = row['path']
            motion = animations.get(name)
            key = row['file'], motion, name
            if key in catalog:
                catalog[key]['maps'].append(index.stem)
                continue
            out = load(object_file(root, row['file']))
            matched = motion and attach(out, load(object_file(root, motion)))
            if opaque:
                if not matched:
                    continue
            else:
                shade(root, out)
            parts = [re.sub(r'[^a-zA-Z0-9 _-]', '_', part) or '_' for part in name.split('\\')]
            path = dest.joinpath(*parts).with_suffix('.glb')
            path.parent.mkdir(parents=True, exist_ok=True)
            if path.exists():
                path = path.with_name(f'{path.stem}-{len(catalog)}.glb')
            with path.open('xb') as stream:
                stream.write(out.finish())
            catalog[key] = {'path': name, 'file': path.relative_to(dest).as_posix(), 'maps': [index.stem],
                            'clips': len(out.doc.get('animations', []))}
    (dest / 'index.json').write_text(json.dumps(list(catalog.values()), indent=2), encoding='utf-8')
    print(len(catalog), 'previews;', sum(bool(x['clips']) for x in catalog.values()), 'animated')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('--opaque', action='store_true', help='only matched rigs, using engine-compatible materials')
    args = parser.parse_args()
    export(args.library, opaque=args.opaque)
