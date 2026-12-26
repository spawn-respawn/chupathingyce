"""Convert static Xbox BSP render sections using an existing halo_maps visual library."""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path

import numpy as np
from PIL import Image

if __package__:
    from . import halo_collision, halo_encounter, halo_maps, halo_preview, halo_world
    from . import halo_environment as environment_fx
    from . import halo_glb as glb
else:
    import halo_collision
    import halo_encounter
    import halo_environment as environment_fx
    import halo_glb as glb
    import halo_maps
    import halo_preview
    import halo_world


def tiled(root, ref, size, scale, rescale=False):
    source = halo_preview.image(root, ref)
    w, h = size
    u = scale * (w/source.width if rescale else 1)
    v = scale * (h/source.height if rescale else 1)
    # Prefilter frequencies above the resolution of the baked diffuse texture.
    source = source.resize((max(1, min(source.width, round(w/max(abs(u), .001)))),
                            max(1, min(source.height, round(h/max(abs(v), .001))))), Image.Resampling.BOX)
    x = (((np.arange(w)+.5)*u/w % 1)*source.width).astype(int)
    y = (((np.arange(h)+.5)*v/h % 1)*source.height).astype(int)
    return np.asarray(source, dtype=np.float32)[y[:,None], x]/255


def combine(base, layer, function):
    if function == 'double_biased_multiply':
        return np.clip(2*base*layer, 0, 1)
    if function == 'multiply':
        return base*layer
    if function == 'double_biased_add':
        return np.clip(base+2*layer-1, 0, 1)
    raise ValueError(f'unknown detail function {function}')


def color_image(values):
    return Image.fromarray(np.rint(np.clip(values, 0, 1)*255).astype(np.uint8))


def detail_program(root, out, mat, diffuse, normal, rescale, size):
    # Preserve full-resolution layers alongside the baked glTF fallback.
    functions = {'multiply':0, 'double_biased_multiply':1, 'double_biased_add':2}
    data = [4,0,2,int(normal)]
    for name in ('base_map','primary_detail_map','secondary_detail_map','micro_detail_map'):
        ref = diffuse[name]
        if not ref:
            data.extend([0]*24)
            continue
        tex = halo_preview.shared_image(root,out,ref)
        slot = out.doc['textures'][tex]['source']+1
        u = v = diffuse.get(name+'_scale',1)
        info = ref['images'][0]
        if rescale and name != 'base_map':
            u *= size[0]/info['width']
            v *= size[1]/info['height']
        key = 'micro_detail_map_function' if name=='micro_detail_map' else 'detail_map_function'
        data.extend([slot,u,v,functions[diffuse[key]['name']],*([0]*20)])
    out.programs.append(data+[0]*(8*44))
    halo_preview.surface(out,mat,'program',[len(out.programs)])


def environment(root, out, mat, attrs):
    diffuse = attrs['diffuse']
    shader = attrs['environment_shader']
    if 'alpha_tested' in shader['flags']['enabled']:
        mat.update(alphaMode='MASK', alphaCutoff=0.5)
    if diffuse['base_map']:
        image = halo_preview.image(root, diffuse['base_map'])
        base = np.asarray(image, dtype=np.float32)/255
        rgb = base[..., :3]
        rescale = 'rescale_detail_maps' in diffuse['diffuse_flags']['enabled']
        layers = {}
        for slot in ('primary', 'secondary', 'micro'):
            key = slot + '_detail_map'
            if diffuse[key]:
                layers[slot] = tiled(root, diffuse[key], image.size, diffuse[key+'_scale'], rescale)
        if layers:
            detail_program(root,out,mat,diffuse,shader['type']['name']=='normal',rescale,image.size)
        # rasterizer_xbox_environment.c: blended terrain selects by base alpha;
        # normal materials select by the second detail texture's alpha.
        if 'primary' in layers or 'secondary' in layers:
            detail = layers['primary'] if 'primary' in layers else layers['secondary']
            if 'secondary' in layers and 'primary' in layers:
                other = layers['secondary']
                weight = (other if shader['type']['name']=='normal' else base)[..., 3:4]
                detail = weight*detail + (1-weight)*other
            rgb = combine(rgb, detail[..., :3], diffuse['detail_map_function']['name'])
        if 'micro' in layers:
            rgb = combine(rgb, layers['micro'][..., :3], diffuse['micro_detail_map_function']['name'])
        baked = color_image(rgb)
        baked.putalpha(image.getchannel('A'))
        mat['pbrMetallicRoughness']['baseColorTexture'] = halo_preview.texture(out, baked)
    glow = attrs['self_illumination']
    if glow['map']:
        masks = halo_preview.image(root, glow['map'])
        colors = np.array([[glow[k+'_on_color'][c] for c in 'rgb']
                           for k in ('primary','secondary','plasma')], dtype=np.float32)
        values = np.asarray(masks, dtype=np.float32)[..., :3] @ colors / 255
        mat['emissiveTexture'] = halo_preview.texture(out, color_image(values))
        mat['emissiveFactor'] = [1,1,1]
        curve = glow['plasma_animation']
        if curve['function']['name']=='slide' and curve['period']>0:
            tex = halo_preview.shared_image(root,out,glow['map'])
            slot = out.doc['textures'][tex]['source']
            off = [glow['plasma_off_color'][k] for k in 'rgb']
            halo_preview.surface(out,mat,'glowMask',[slot,glow['map_scale'] or 1,
                    curve['period'],curve['phase'],*colors.ravel().tolist(),*off])


def unpack_vectors(bits):
    # Halo's signed 11:11:10 normals use one's complement, not two's complement.
    def component(shift, sign):
        x = bits >> shift
        return (x & (sign-1))/(sign-1) - ((x & sign) != 0)
    return np.column_stack((component(0,1024), component(22,512), -component(11,1024)))


def incident_light(bits, basis):
    # The packed vector's squared magnitude controls directional vs ambient light.
    ray = unpack_vectors(bits)
    energy = (ray*ray).sum(axis=1)
    unit = ray / np.sqrt(np.maximum(energy,1e-12))[:,None]
    axes = [(unit * unpack_vectors(basis[:,i])).sum(axis=1) for i in (2,1,0)]
    return np.column_stack((*axes,np.minimum(1,energy)))


def vectors(bits):
    xyz = unpack_vectors(bits)
    lengths = np.linalg.norm(xyz, axis=1)
    if np.any(lengths == 0):
        raise ValueError('zero BSP normal')
    return xyz / lengths[:,None]


def ktx2_sources(rows):
    # A shared PNG need not imply identical authored lower levels.
    sources = {}
    for row in rows:
        for image in row.get('images', []):
            if 'ktx2' in image:
                key = tuple(image['files'])
                sources.setdefault(key, set()).add(image['ktx2'])
    if not sources:
        raise ValueError('rebuild library with halo_maps --ktx2')
    return {key: next(iter(names)) for key, names in sources.items() if len(names) == 1}


class Section:
    def __init__(self, cache, reference, rows, root):
        start, size, magic = struct.unpack_from('<III', cache.data, reference)
        if size < 24 or start+size > len(cache.data) or cache.data[start+20:start+24] != b'psbs':
            raise ValueError('invalid BSP header')
        self.raw = memoryview(cache.data)[start:start+size]
        self.magic = magic
        self.root = root
        self.rows = rows
        self.out = glb.Glb()
        self.materials = {}
        self.shaders = {}
        self.lightmaps = {}
        self.textures = {}
        self.stats = {}
        self.atlases = {}
        self.sky = None
        self.fog = None
        self.triangles = 0

    def u32(self, offset):
        return struct.unpack_from('<I', self.raw, offset)[0]

    def pointer(self, offset, size):
        start = self.u32(offset)-self.magic
        if start < 0 or start+size > len(self.raw):
            raise ValueError('BSP pointer outside section')
        return start

    def records(self, offset, stride):
        size = self.u32(offset)*stride
        first = self.pointer(offset+4, size) if size else 0
        return range(first, first+size, stride)

    def texture(self, filename):
        if filename in self.textures:
            return self.textures[filename]
        if self.out.ktx2 is not None:
            slot = halo_preview.source_texture(self.root, self.out, (filename,))
            self.textures[filename] = slot
            return slot
        data = halo_preview.object_file(self.root, filename).read_bytes()
        source = self.out.add('images', {'mimeType': 'image/png', 'bufferView': self.out.view(data)})
        self.textures[filename] = self.out.add('textures', {'source': source})
        return self.textures[filename]

    def atmosphere(self, cache, scenario):
        skies = cache.array(scenario+48, 16)
        if not skies:
            return
        p = self.pointer(0, 648)
        selected = environment_fx.dominant_sky(self.raw, self.records(p+308,104))
        slot = cache.u32(skies[selected or 0]+12) & 65535
        if slot == 65535:
            return
        kind, _, sky = cache.tags[slot]
        if kind != 'sky ' or sky < 0:
            raise ValueError('invalid sky reference')
        model = cache.u32(sky+12) & 65535
        if selected is not None and model != 65535:
            self.sky = self.rows[model]['file']
        fog = sky + (88 if selected is not None else 120)
        color = struct.unpack_from('<3f', cache.data, fog)
        density, start, end = struct.unpack_from('<3f', cache.data, fog+20)
        if density > 0 and end > start:
            self.fog = [*color, start*glb.METERS, end*glb.METERS, density]

    def shader(self, index):
        row = self.rows[index]
        path = row['file']
        if not path.endswith('.json'):
            raise ValueError('invalid shader reference')
        try:
            params = json.loads(halo_preview.object_file(self.root, path).read_bytes())
        except (ValueError, OSError) as exc:
            raise ValueError(f'cannot load {path}') from exc
        kind = params['class']
        attrs = params['parameters'][kind+'_attrs']
        pbr: dict = {'metallicFactor': 0, 'roughnessFactor': 1}
        mat = {'name': row['path'], 'doubleSided': True, 'pbrMetallicRoughness': pbr,
               'extras': {'shader': path, 'class': kind}}
        if kind == 'senv':
            environment(self.root, self.out, mat, attrs)
        else:
            if params['preview']:
                pbr['baseColorTexture'] = {'index': self.texture(params['preview'])}
            halo_preview.transparent(self.out, mat, kind, attrs)
        halo_preview.effects(self.root, self.out, mat, params, self.atlases)
        if self.fog:
            halo_preview.surface(self.out, mat, 'fog', self.fog)
        return mat, params['scale']

    def material(self, shader, lightmap):
        key = shader, lightmap
        if key not in self.materials:
            if shader not in self.shaders:
                self.shaders[shader] = self.shader(shader)
            source, scale = self.shaders[shader]
            mat = source.copy()
            if lightmap:
                if lightmap not in self.lightmaps:
                    self.lightmaps[lightmap] = self.texture(lightmap)
                mat['occlusionTexture'] = {'index': self.lightmaps[lightmap], 'texCoord': 1}
                mat['extensions'] = {**source.get('extensions', {}), 'CHUPA_lightmap': {}}
                halo_preview.extension(self.out, 'CHUPA_lightmap')
            self.materials[key] = self.out.add('materials', mat), scale
        return self.materials[key]

    def primitive(self, m, surfaces, lightmap):
        first, count = struct.unpack_from('<II', self.raw, m+20)
        n = self.u32(m+180)
        if not 0 < n <= 65535 or not count or first+count > len(surfaces):
            raise ValueError('invalid BSP draw range')
        # Xbox stores descriptor pointers, then pointers into the BSP-local address space.
        start = self.pointer(self.pointer(m+192, 8)+4, n*32)
        verts = np.frombuffer(self.raw, dtype='<3f4,<3u4,<2f4', count=n, offset=start)
        pos = verts['f0'][:,[0,2,1]] * [glb.METERS, glb.METERS, -glb.METERS]
        normals = vectors(verts['f1'][:,0])
        faces = np.frombuffer(self.raw, '<u2', count=count*3, offset=surfaces[first]).reshape(-1,3)
        if faces.max() >= n:
            raise ValueError('BSP triangle index outside material')
        material, scale = self.material(self.u32(m+12) & 65535, lightmap)
        attrs = {'POSITION': self.out.accessor(pos, 'VEC3', bounds=True),
                 'NORMAL': self.out.accessor(normals, 'VEC3'),
                 'TEXCOORD_0': self.out.accessor(verts['f2'] * [x or 1 for x in scale], 'VEC2')}
        if lightmap:
            if self.u32(m+200) != n:
                raise ValueError('inconsistent BSP lightmap stream')
            offset = self.pointer(self.pointer(m+212, 8)+4, n*8)
            light = np.frombuffer(self.raw, '<i2', count=n*4, offset=offset).reshape(n,4)
            attrs['TEXCOORD_1'] = self.out.accessor(light[:,2:]/32767, 'VEC2')
            bits = np.frombuffer(self.raw, '<u4', count=n*2, offset=offset)[::2]
            attrs['_CHUPA_INCIDENT'] = self.out.accessor(incident_light(bits,verts['f1']), 'VEC4')
        self.triangles += count
        indices = self.out.accessor(faces[:,[0,2,1]].ravel(), 'SCALAR', integer=True)
        return {'attributes': attrs, 'indices': indices, 'material': material}

    def build(self, cache=None, scenario=None, live=False, encounter=None, ktx2=False):
        if ktx2:
            self.out.ktx2 = ktx2_sources(self.rows)
        p = self.pointer(0, 648)
        surfaces = self.records(p+248, 6)
        halo_preview.extension(self.out,'CHUPA_display_space')
        self.out.doc.setdefault('extensions',{})['CHUPA_display_space'] = {}
        primitives = self.out.doc['meshes'][0]['primitives']
        for group in self.records(p+260, 32):
            index = struct.unpack_from('<h', self.raw, group)[0]
            lightmap = None
            if index >= 0:
                bitmap = self.rows[self.u32(p+12) & 65535]
                lightmap = bitmap['images'][index]['files'][0]
            for m in self.records(group+20, 256):
                primitives.append(self.primitive(m, surfaces, lightmap))
        if self.triangles != len(surfaces):
            raise ValueError('BSP surface count mismatch')
        if not primitives:
            return None  # d40_space is a real, empty section.
        self.out.add('nodes', {'mesh': 0})
        self.out.doc['scenes'][0]['nodes'] = [0]
        if cache is not None:
            live_nodes = {}
            self.stats = halo_world.compile_world(self,cache,scenario,live_nodes if live else None)
            if encounter is not None:
                halo_encounter.bind(self, cache, scenario, encounter)
            if live:
                self.stats['liveSlots'] = self.add_live_slots(cache, live_nodes)
        if ktx2:
            self.stats.update(self.out.ktx2_stats)
            if any(img['mimeType'] != 'image/ktx2' for img in self.out.doc['images']):
                raise ValueError('unconverted level image')
        return self.out.finish()

    def add_live_slots(self, cache, live_nodes):
        """Reuse placed scenery/devices and reserve slots for dynamic meshes."""
        doc = self.out.doc
        slots, rigs, palette = [], [], []
        first = 0
        for index, node in enumerate(doc['nodes']):
            if 'mesh' not in node:
                continue
            count = len(doc['meshes'][node['mesh']]['primitives'])
            if index in live_nodes:
                slots.append([live_nodes[index], first, count])
            first += count
        self.stats['livePlacements'] = len(slots)
        self.stats['livePowerups'] = 0
        for tag, (kind, name, offset) in enumerate(cache.tags):
            if kind == 'eqip':
                effect = struct.unpack_from('<H', cache.data, offset+776)[0]
                if not 1 <= effect <= 5:
                    continue
            elif kind != 'vehi':
                continue
            model = cache.u32(offset+52) & 65535
            if model == 65535:
                continue
            base = len(palette)
            mesh, _ = halo_world.add_mesh(self, model, cache, palette=palette if kind == 'vehi' else None)
            placement = {'name': name, 'mesh': mesh}
            if kind == 'vehi':
                rigs.append([tag, base, len(palette) - base])
                placement['skin'] = 0
            else:
                self.stats['livePowerups'] += 8
            count = len(doc['meshes'][mesh]['primitives'])
            for _ in range(8):
                node = self.out.add('nodes', placement.copy())
                doc['scenes'][0]['nodes'].append(node)
                slots.append([tag, first, count])
                first += count
        if palette:
            joints = [self.out.add('nodes', {'name': f'live-{i}'}) for i in range(len(palette))]
            # glTF requires a common root. Live matrices are absolute, so the
            # identity hierarchy only defines stable palette order.
            if len(joints) > 1:
                doc['nodes'][joints[0]]['children'] = joints[1:]
            doc['scenes'][0]['nodes'].append(joints[0])
            self.out.add('skins', {'joints': joints, 'inverseBindMatrices': self.out.accessor(palette, 'MAT4')})
            halo_world.stream(self.out, 'rigs', rigs)
            self.stats['liveJoints'] = len(joints)
        if len(slots) > 256:
            raise ValueError('live entity batch exceeds 256 slots')
        halo_world.stream(self.out, 'bindings', slots)
        return len(slots)


def read_index(path):
    try:
        return json.loads(path.read_bytes())
    except (OSError, ValueError) as exc:
        raise ValueError(f'cannot read visual index: {path}') from exc


def starting_locations(cache, scenario):
    starts = []
    for offset in cache.array(scenario + 852, 52):
        x, y, z, facing, team, bsp, *modes = struct.unpack_from('<4f6h', cache.data, offset)
        if not all(map(math.isfinite, (x, y, z, facing))):
            raise ValueError('invalid player start')
        starts.append({'position': [x, y, z], 'facing': facing, 'team': team, 'bsp': bsp, 'modes': modes})
    return starts


def export(root, output, names=None, live=False, collision=False, encounter=False, ktx2=False):
    if encounter:
        if live or names != ['bloodgulch']:
            raise ValueError('--encounter requires --names bloodgulch without --live')
        collision = True
    if live and names != ['bloodgulch']:
        raise ValueError('--live requires --names bloodgulch')
    root, output = root.resolve(), output.resolve()
    if output.is_relative_to(root):
        raise ValueError('use a new directory outside the visual library')
    manifest = read_index(root/'manifest.json')
    sources = sorted((root/'source').glob('*.map'))
    if names:
        sources = [s for s in sources if s.stem in names]
        if set(names) != {s.stem for s in sources}:
            raise ValueError('unknown map name')
    output.mkdir(parents=True)
    catalog = []
    for source in sources:
        packed = source.read_bytes()
        if hashlib.sha256(packed).hexdigest() != manifest[source.name]['sha256']:
            raise ValueError(f'map checksum mismatch: {source.name}')
        cache = halo_maps.Cache(packed)
        rows = read_index(root/(source.name+'.json'))
        scenario = next(p for k, _, p in cache.tags if k == 'scnr')
        for i, ref in enumerate(cache.array(scenario+1444, 32)):
            slot = cache.u32(ref+28) & 65535
            if rows[slot]['type'] != 'sbsp':
                raise ValueError('invalid BSP tag')
            section = Section(cache, ref, rows, root)
            section.atmosphere(cache, scenario)
            filename = f'{source.stem}-{i:02}.glb'
            entry = {'map': source.name, 'path': rows[slot]['path']}
            if collision:
                starts = [s for s in starting_locations(cache, scenario) if s['bsp'] in (i, -1)]
                if starts:
                    entry['starts'] = starts
                    entry['spawns'] = Path(filename).stem + '.spawn'
                    with (output / entry['spawns']).open('xb') as stream:
                        for s in starts:
                            stream.write(struct.pack('<4f6h', *s['position'], s['facing'], s['team'],
                                                     s['bsp'], *s['modes']))
                entry['collision'] = halo_collision.export(section, output, Path(filename).stem)
            if encounter:
                entry['objects'] = 'objects.json'
            data = section.build(cache, scenario, live, output / 'objects.json' if encounter else None, ktx2)
            if data is None:
                catalog.append({**entry, 'triangles': 0, 'lightmaps': 0})
                continue
            with (output/filename).open('xb') as stream:
                stream.write(data)
            catalog.append({**entry, 'file': filename,
                            'triangles': section.triangles, 'lightmaps': len(section.lightmaps),
                            'sky': section.sky, 'fog': section.fog, 'reflections': len(section.atlases), **section.stats})
            print(filename, section.triangles, flush=True)
    (output/'index.json').write_bytes(halo_maps.visuals.encode(catalog))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--names', nargs='+', help='only export these map basenames')
    parser.add_argument('--live', action='store_true', help='bind scenery, devices, vehicles and power-ups to live entities')
    parser.add_argument('--ktx2', action='store_true', help='embed RGBA8 KTX2 for the native Halo renderer')
    parser.add_argument('--collision', action='store_true', help='write standalone collision BSP sidecars')
    parser.add_argument('--encounter', action='store_true', help='export Blood Gulch pickup and target demo')
    args = parser.parse_args()
    export(args.library, args.output, args.names, args.live, args.collision, args.encounter, args.ktx2)
