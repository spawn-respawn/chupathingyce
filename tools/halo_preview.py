"""Build editable Blender previews from a completed halo_maps export, never from tags."""
import argparse
import hashlib
import io
import json
import math
import re
import struct
from pathlib import Path

import numpy as np
from PIL import Image

if __package__:
    from . import halo_glb as glb
    from . import halo_visuals
else:
    import halo_glb as glb
    import halo_visuals


def object_file(root, name):
    if not re.fullmatch(r'objects/[0-9a-f]{2}/[0-9a-f]{64}\.(png|glb|json|ktx2)', name):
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


def ktx_texture(out, data, authored):
    source = out.add('images', {'mimeType': 'image/ktx2', 'bufferView': out.view(data)})
    faces, levels = struct.unpack_from('<II', data, 36)
    out.ktx2_stats['ktx2Images'] += 1
    out.ktx2_stats['ktx2Sources'] += int(authored)
    out.ktx2_stats['ktx2Cubes'] += int(faces == 6)
    out.ktx2_stats['ktx2Levels'] += levels
    return out.add('textures', {'source': source})


def source_texture(root, out, files):
    if files in out.ktx2_slots:
        return out.ktx2_slots[files]
    name = out.ktx2.get(files)
    if name:
        data = object_file(root, name).read_bytes()
        if hashlib.sha256(data).hexdigest() != Path(name).stem or struct.unpack_from('<I', data, 36)[0] != len(files):
            raise ValueError(f'KTX2 source mismatch: {name}')
        slot = ktx_texture(out, data, True)
    elif len(files) == 1:
        with Image.open(object_file(root, files[0])) as src:
            slot = texture(out, src)['index']
    else:
        raise ValueError('missing or ambiguous authored cube')
    out.ktx2_slots[files] = slot
    return slot


def texture(out, image):
    if out.ktx2 is not None:
        data = halo_visuals.rgba_ktx2(image.width, image.height, 1, [image.convert('RGBA').tobytes()])
        return {'index': ktx_texture(out, data, False)}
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
            mat.setdefault('extensions', {})['KHR_materials_specular'] = {'specularTexture': texture(out, spec)}
            pbr['roughnessFactor'] = 0.42
            extension(out, 'KHR_materials_specular')
        glow = masks.getchannel('G')
        if glow.getbbox():
            emission = Image.composite(base, Image.new('RGBA', base.size, 'black'), glow)
            mat['emissiveTexture'] = texture(out, emission)
            tint = attrs['self_illumination']['color_upper_bound']
            mat['emissiveFactor'] = [max(0, min(1, tint[k])) for k in 'rgb']
    if maps['detail_map']:
        detail = image(root, maps['detail_map'])
        pbr['baseColorTexture'] = texture(out, detail_color(base, detail, maps, masks))


def extension(out, name):
    used = out.doc.setdefault('extensionsUsed', [])
    if name not in used:
        used.append(name)


def transparent(out, mat, kind, attrs):
    mat['alphaMode'] = 'BLEND'
    pbr = mat['pbrMetallicRoughness']
    if kind in ('sgla', 'swat'):
        pbr['baseColorFactor'] = [1, 1, 1, 0.35]
        pbr['roughnessFactor'] = 0.1
    if kind in ('smet', 'spla') and 'baseColorTexture' in pbr:
        mat['emissiveTexture'] = pbr['baseColorTexture']
        mat['emissiveFactor'] = [1, 1, 1]
    if kind in ('schi', 'sotr'):
        key = 'chicago_shader' if kind == 'schi' else 'generic_transparent_shader'
        blend = attrs[key]['framebuffer_blend_function']['name']
        extensions = {'add':'CHUPA_additive', 'multiply':'CHUPA_multiply',
                      'component_max':'CHUPA_maximum', 'alpha_multiply_add':'CHUPA_alpha_add'}
        if blend in extensions:
            extension(out, extensions[blend])
            mat.setdefault('extensions', {})[extensions[blend]] = {}


def motion(stage):
    def rate(axis):
        curve = stage.get(axis + '_animation', {})
        if curve.get('function', {}).get('name') != 'slide' or not curve['period']:
            return 0
        return curve['scale']/curve['period']
    return [rate('u'), rate('v'), math.radians(rate('rotation'))]


def surface(out, mat, key, values):
    extension(out, 'CHUPA_surface')
    mat.setdefault('extensions', {}).setdefault('CHUPA_surface', {})[key] = values


def cube_atlas(root, ref):
    # Xbox stores +X,+Y,-X,-Y,+Z,-Z. The exporter maps (x,y,z) to
    # (x,z,-y), and glb_basis makes that (y,x,z) in engine space.
    # Swap the face axes and transform the in-face UVs as well.
    info = ref['images'][0]
    w, h = info['width'], info['height']
    atlas = Image.new('RGB', (3*w, 2*h))
    if w != h:
        raise ValueError('expected square cube faces')
    for i, face in enumerate((1,3,0,2,4,5)):
        with Image.open(object_file(root, info['files'][face])) as src:
            transform = Image.Transpose.TRANSPOSE if i == 5 else Image.Transpose.TRANSVERSE
            atlas.paste(src.transpose(transform), ((i%3)*w, (i//3)*h))
    return atlas


def shared_image(root, out, ref):
    key = ref['images'][0]['files'][0]
    if out.ktx2 is not None:
        return source_texture(root, out, (key,))
    if key not in out.shared_images:
        out.shared_images[key] = texture(out, image(root,ref))['index']
    return out.shared_images[key]


def combiner_channel(channel, *, alpha=False):
    data = []
    for letter in 'ABCD':
        operand = channel['input_'+letter]
        index = operand['input']['value']
        # The port's shader_stage_alpha_input_registers reverses the two banks
        # relative to RGB. Use the engine's shared RGB/replicated-alpha order.
        if alpha and 5 <= index < 25:
            index += 10 if index < 15 else -10
        data.extend((index, operand['mapped_to']['value']))
    for pair in ('AB','CD'):
        result = channel['output_'+pair]
        data.extend((result.get('output',result)['value'],result.get('function',{}).get('value',0)))
    return [*data, channel['output_AB_CD_mux_sum']['value'], channel['output_mapping']['value']]


def program(root, out, mat, attrs):
    maps, stages = attrs['maps'], attrs.get('stages', [])
    if len(maps)>4 or len(stages)>8:
        raise ValueError('surface exceeds Xbox stage budget')
    shader = attrs.get('generic_transparent_shader') or attrs['chicago_shader']
    fade = shader['framebuffer_fade_mode']['value']
    data: list[float] = [len(maps),len(stages),int('stages' not in attrs),fade]
    for layer in maps:
        slot = 0
        if layer['bitmap']:
            tex = shared_image(root,out,layer['bitmap'])
            slot = out.doc['textures'][tex]['source']+1
        scale = [(layer['map_'+axis+'_scale'] or 1)/(maps[0]['map_'+axis+'_scale'] or 1)
                 for axis in ('u','v')]
        flags = layer['flags']['enabled']
        sampler = sum(1<<i for i,key in enumerate(('unfiltered','u_clamped','v_clamped','alpha_replicate'))
                      if key in flags)
        center = layer['rotation_center']
        data.extend([slot,*scale,layer['map_u_offset'],layer['map_v_offset'],math.radians(layer['map_rotation']),
                     center['x'],center['y'],sampler,layer.get('color_function',{}).get('value',0),
                     layer.get('alpha_function',{}).get('value',0),0])
        for axis in ('u','v','rotation'):
            curve = layer[axis+'_animation']
            value = curve['scale']
            data.extend([curve['function']['value'], curve['period'], curve['phase'],
                         math.radians(value) if axis == 'rotation' else value])
    data.extend([0]*(4-len(maps))*24)
    for stage in stages:
        data.extend([stage['flags']['bits'],stage['color0_anim_function']['value'],
                     stage['color0_anim_period'],stage['color0_source']['value']])
        for name in ('color0_anim_lower_bound','color0_anim_upper_bound','color1'):
            data.extend(stage[name][k] for k in 'rgba')
        for channel in ('color','alpha'):
            data.extend(combiner_channel(stage[channel],alpha=channel=='alpha'))
    data.extend([0]*(8-len(stages))*44)
    out.programs.append(data)
    surface(out,mat,'program',[len(out.programs)])


def effects(root, out, mat, params, atlases):
    kind = params['class']
    attrs = params['parameters'][kind+'_attrs']
    stage = attrs.get('texture_scrolling', {})
    if kind in ('schi','sotr') and attrs['maps']:
        stage = attrs['maps'][0]
    rates = motion(stage)
    if any(rates):
        surface(out, mat, 'motion', rates)
    if kind in ('schi','sotr'):
        program(root,out,mat,attrs)
    bump = attrs.get('bump_properties', {})
    ref = bump.get('map') or attrs.get('reflection_properties',{}).get('bump_map')
    if ref and ref['images'][0]['format'] == 17:
        mat['normalTexture'] = {'index': shared_image(root,out,ref)}
        scale = bump.get('map_scale') or 1
        surface(out,mat,'bump',[bump.get('map_scale_x') or scale,bump.get('map_scale_y') or scale])
    reflection = attrs.get('reflection') or attrs.get('reflection_properties') or attrs.get('water_shader')
    if not reflection:
        return
    ref = reflection.get('cube_map') or reflection.get('map') or reflection.get('reflection_map')
    if not ref or ref['images'][0]['type'] != 'cube':
        return
    colors = []
    for angle in ('perpendicular', 'parallel'):
        tint = reflection.get(angle+'_tint_color', {})
        colors.extend(reflection[angle+'_brightness']*tint.get(k,1) for k in 'rgb')
    if not any(colors):
        return
    key = tuple(ref['images'][0]['files'])
    if key not in atlases:
        tex = (source_texture(root, out, key) if out.ktx2 is not None else
               texture(out, cube_atlas(root, ref))['index'])
        atlases[key] = out.doc['textures'][tex]['source']
    mask = int(kind == 'senv' and attrs['environment_shader']['type']['name'] == 'normal')
    if kind == 'senv' and reflection['reflection_type']['name'] == 'bumped_cubemap':
        # Environment shaders store the reflection curve's colors under specular.
        colors = [attrs['specular'][angle+'_tint_color'][k]
                  for angle in ('perpendicular','parallel') for k in 'rgb']
        spec = attrs['specular']
        flags = spec['specular_flags']['enabled']
        if 'lightmap_is_specular' in flags and spec['brightness']>0:
            surface(out,mat,'bakedHighlight',[spec['brightness'],int('extra_shiny' in flags),
                                             int('overbright' in flags)])
        surface(out,mat,'reflectionCurve',[reflection['perpendicular_brightness'],
                reflection['parallel_brightness'],reflection['lightmap_brightness_scale']])
    surface(out, mat, 'reflection', [atlases[key], *colors, mask])


def shade(root, out):
    atlases = {}
    for mat in out.doc['materials']:
        params = mat['extras']['halo']
        effects(root, out, mat, params, atlases)
        kind = params['class']
        attrs = params['parameters'][kind + '_attrs']
        if kind == 'soso':
            model_shader(root, out, mat, attrs)
        elif kind == 'senv':
            bump = attrs['bump_properties']['map']
            if bump and bump['images'][0]['format'] == 17:
                mat['normalTexture'] = texture(out, image(root, bump))
        else:
            transparent(out, mat, kind, attrs)


def export(root, *, opaque=False, output=None):
    dest = output or root / ('animated' if opaque else 'previews')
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
    parser.add_argument('--output', type=Path, help='new directory for previews')
    args = parser.parse_args()
    export(args.library, opaque=args.opaque, output=args.output)
