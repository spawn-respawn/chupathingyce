"""Compile visual placement, atmosphere and emitter data into independent scene records."""
import struct
from collections import Counter

import numpy as np

if __package__:
    from . import halo_environment, halo_glb, halo_preview
else:
    import halo_environment
    import halo_glb
    import halo_preview

M = halo_glb.METERS


def stream(out, name, rows):
    if not len(rows):
        return
    values = np.asarray(rows, dtype='<f4')
    if not np.isfinite(values).all():
        raise ValueError(f'nonfinite {name}')
    index = out.view(values.tobytes())
    out.doc['bufferViews'][index]['name'] = 'CHUPA_' + name + '_1'


def transform(point, angles):
    yaw, pitch, roll = angles
    cy, cp, cr = np.cos(angles)
    sy, sp, sr = np.sin((yaw, pitch, roll))
    rotation = np.array([[cy*cp, -sy*cr-cy*sp*sr, sy*sr-cy*sp*cr],
                         [sy*cp, cy*cr-sy*sp*sr, -cy*sr-sy*sp*cr],
                         [sp, cp*sr, cp*cr]])
    basis = np.array([[1,0,0], [0,0,1], [0,-1,0]])
    result = np.eye(4)
    result[:3,:3] = basis @ rotation @ basis.T
    result[:3,3] = basis @ point * M
    return result.T.ravel().tolist()


def partition(section, p):
    """Replace cache pointers and leaf indirection with engine-space splitting planes."""
    bsp = section.records(p+176,96)[0]
    nodes = section.records(bsp,12)
    planes = section.records(bsp+12,16)
    leaves = section.records(p+224,16)
    if not nodes:
        return np.empty((0,6))
    tree = np.frombuffer(section.raw, '<i4', len(nodes)*3, nodes.start).reshape(-1,3)
    equations = np.frombuffer(section.raw, '<f4', len(planes)*4, planes.start).reshape(-1,4)
    clusters = np.frombuffer(section.raw, '<i2', len(leaves)*8, leaves.start).reshape(-1,8)[:,4]
    if tree[:,0].min() < 0 or tree[:,0].max() >= len(planes):
        raise ValueError('bad BSP plane')
    eq = equations[tree[:,0]][:,[1,0,2,3]]
    eq[:,3] *= M
    children = tree[:,1:].copy()
    mask = (children < 0) & (children != -1)
    indices = children[mask] & 0x7fffffff
    if np.any(indices >= len(clusters)) or np.any(children >= len(nodes)):
        raise ValueError('bad BSP child')
    children[mask] = -2-clusters[indices].astype(np.int32)
    return np.column_stack((eq, children))


def zone_at(tree, xyz):
    branch = 0
    for _ in range(min(512,len(tree))):
        a,b,c,d,back,front = tree[branch]
        branch = int(front if a*xyz[0]+b*xyz[1]+c*xyz[2] >= d else back)
        if branch < 0:
            return -branch-2
    return -1


def scenery(cache, scenario):
    for offset, stride in ((528,72), (660,64), (684,64), (708,88)):
        palette = cache.array(scenario+offset+12,48)
        for obj in cache.array(scenario+offset,stride):
            slot, _, flags, _, *pose = struct.unpack_from('<4h6f',cache.data,obj)
            if slot < 0 or flags & 1:
                continue
            tag = cache.u32(palette[slot]+12) & 65535
            if tag == 65535:
                continue
            kind,name,p = cache.tags[tag]
            if kind not in ('scen','mach','ctrl','lifi'):
                raise ValueError('unexpected scenery class')
            point = np.array(pose[:3])
            yield tag, p, name, point, pose[3:]


def attachment_markers(cache, model, source):
    """Marker positions use model-space joint transforms, never skinning matrices."""
    if not source.doc.get('skins'):
        return {}
    accessor = source.doc['accessors'][source.doc['skins'][0]['inverseBindMatrices']]
    offset = source.doc['bufferViews'][accessor['bufferView']]['byteOffset']
    inverse = np.frombuffer(source.binary,'<f4',accessor['count']*16,offset).reshape(-1,4,4)
    joints = np.linalg.inv(inverse.transpose(0,2,1))
    markers = {}
    for group in cache.array(cache.tags[model][2]+172,64):
        name = cache.name(group).casefold()
        for entry in cache.array(group+52,32):
            _,permutation,joint,_,x,y,z = struct.unpack_from('<4B3f',cache.data,entry)
            if permutation in (0,255) and joint < len(joints):
                local = joints[joint] @ [x*M,z*M,-y*M,1]
                markers.setdefault(name,[]).append(local)
    return markers


def add_mesh(section, model, cache, *, palette=None):
    """Share one bind-pose mesh across every placement of this model."""
    out = section.out
    source = halo_preview.load(halo_preview.object_file(section.root, section.rows[model]['file']))
    def attribute(index):
        item = source.doc['accessors'][index]
        view = source.doc['bufferViews'][item['bufferView']]
        start = view['byteOffset']
        buffer = out.view(source.binary[start:start+view['byteLength']])
        return out.add('accessors', {**item,'bufferView': buffer})
    materials = []
    for mat in source.doc['materials']:
        params = mat['extras']['halo']
        kind = params['class']
        attrs = params['parameters'][kind+'_attrs']
        if params['preview']:
            mat['pbrMetallicRoughness']['baseColorTexture']['index'] = section.texture(params['preview'])
        if kind == 'soso':
            flags = attrs['model_shader']['flags']['enabled']
            if 'not_alpha_tested' not in flags:
                mat.update(alphaMode='MASK',alphaCutoff=.5)
        elif kind != 'senv':
            halo_preview.transparent(out,mat,kind,attrs)
        halo_preview.effects(section.root,out,mat,params,section.atlases)
        del mat['extras']
        materials.append(out.add('materials',mat))
    base = count = 0
    if palette is not None:
        # Live rigs share one GPU palette. Keep source joint order, including
        # non-parent-first models: the simulation supplies absolute matrices.
        base = len(palette)
        skin = source.doc['skins'][0]
        inverse = source.doc['accessors'][skin['inverseBindMatrices']]
        count = len(skin['joints'])
        if not count or inverse['count'] != count or base + count > 60:
            raise ValueError('invalid live joint palette')
        offset = source.doc['bufferViews'][inverse['bufferView']]['byteOffset']
        palette.extend(np.frombuffer(source.binary, '<f4', count*16, offset).reshape(count, 16))
    primitives = []
    for item in source.doc['meshes'][0]['primitives']:
        attrs = {k:attribute(v) for k,v in item['attributes'].items() if k in ('POSITION','NORMAL','TEXCOORD_0')}
        if palette is not None:
            joints = source.doc['accessors'][item['attributes']['JOINTS_0']]
            offset = source.doc['bufferViews'][joints['bufferView']]['byteOffset']
            ids = np.frombuffer(source.binary, '<u2', joints['count']*4, offset).reshape(-1, 4)
            if joints['componentType'] != 5123 or np.any(ids >= count):
                raise ValueError('invalid live joint index')
            attrs['JOINTS_0'] = out.accessor(ids + base, 'VEC4', integer=True)
            attrs['WEIGHTS_0'] = attribute(item['attributes']['WEIGHTS_0'])
        primitives.append({'attributes':attrs, 'indices':attribute(item['indices']),
                           'material':materials[item['material']]})
    return out.add('meshes', {'primitives':primitives}), attachment_markers(cache,model,source)


def atmosphere(cache, sky, outdoor):
    if sky is None:
        return [0]*6
    start = sky + (88 if outdoor else 120)
    color = struct.unpack_from('<3f',cache.data,start)
    density, near, far = struct.unpack_from('<3f',cache.data,start+20)
    return [*color, near*M, far*M, density] if far > near and density > 0 else [0]*6


def sky_motion(section, sky_id, graph):
    if graph == 65535:
        return
    library = halo_preview.load(halo_preview.object_file(section.root, section.rows[graph]['file']))
    clip = library.doc['animations'][0]
    for channel in clip['channels']:
        if channel['target'] != {'node':0,'path':'rotation'}:
            continue
        sampler = clip['samplers'][channel['sampler']]
        acc = library.doc['accessors'][sampler['output']]
        view = library.doc['bufferViews'][acc['bufferView']]
        quats = np.frombuffer(library.binary,'<f4',acc['count']*4,view['byteOffset']).reshape(-1,4)
        # glb_basis rotates the GLB quaternion vector into renderer axes.
        return [[sky_id,-z,x,y,w] for x,y,z,w in quats]


def light(cache, p, position):
    radius = struct.unpack_from('<f',cache.data,p+4)[0]*M
    colors = np.array(struct.unpack_from('<8f',cache.data,p+56)).reshape(2,4)[:,1:]
    rgb = np.maximum(*colors)
    if radius > 0 and rgb.max() > 0:
        return [*position,radius,*rgb,float(np.linalg.norm(colors[0]-colors[1]) > .01)]


def particle(section, tag, position, radius, speed, color, count, weather):
    if tag >= len(section.rows) or not section.rows[tag].get('images'):
        return None
    name = section.rows[tag]['images'][0]['files'][0]
    tex = section.texture(name)
    image = section.out.doc['textures'][tex]['source']
    return [*position,radius,speed,*color,float(count),image,weather]


def weather_systems(section, cache, p):
    for i, slot in enumerate(section.records(p+436,240)):
        tag = section.u32(slot+44)&65535
        if tag == 65535:
            continue
        kind,_,weather = cache.tags[tag]
        if kind != 'rain':
            continue
        for t in cache.array(weather+36,604):
            density, = struct.unpack_from('<f', cache.data,t+164)
            radius, = struct.unpack_from('<f',cache.data,t+252)
            alpha,r,g,b = struct.unpack_from('<4f',cache.data,t+324)
            speed, = struct.unpack_from('<f',cache.data,t+204)
            yield particle(section,cache.u32(t+416)&65535,[0,0,0],radius*M*.1,
                           max(.2,speed*M),[r,g,b,alpha],min(2048,max(8,int(density*400))),i+1)


def effects(section, cache, offset, position):
    for event in cache.array(offset+52,68):
        for part in cache.array(event+56,232):
            tag = cache.u32(part+96)&65535
            if tag == 65535 or cache.tags[tag][0]!='part':
                continue
            bitmap = cache.u32(cache.tags[tag][2]+16)&65535
            count, = struct.unpack_from('<h',cache.data,part+110)
            speed, = struct.unpack_from('<f',cache.data,part+136)
            radius, = struct.unpack_from('<f',cache.data,part+164)
            alpha,r,g,b = struct.unpack_from('<4f',cache.data,part+192)
            yield particle(section,bitmap,position,max(.02,radius*M),speed*M,[r,g,b,alpha],
                           min(64,max(1,count)),0)


def particle_system(section, cache, offset, position):
    for kind in cache.array(offset+92,128):
        count = cache.u32(kind+36)
        for state in cache.array(kind+116,376)[:1]:
            tag = cache.u32(state+60)&65535
            alpha,r,g,b = struct.unpack_from('<4f',cache.data,state+96)
            scale, = struct.unpack_from('<f',cache.data,state+72)
            yield particle(section,tag,position,max(.02,scale*M),.5,[r,g,b,alpha],min(64,max(1,count)),0)


def fog_volume(section, cache, bsp, ref):
    """A signed cluster designator is either a region or a plane into a region."""
    empty = [0]*10
    if ref == -1:
        return empty
    region = ref
    x,y,z,d = 0,0,0,1
    if ref < 0:
        plane = section.records(bsp+376,32)[ref & 32767]
        region,_,x,y,z,d = struct.unpack_from('<2h4f',section.raw,plane)
    if region < 0:
        return empty
    entry = section.records(bsp+388,40)[region]
    index, = struct.unpack_from('<h',section.raw,entry+36)
    if index < 0:
        return empty
    slot = section.records(bsp+400,136)[index]
    tag = section.u32(slot+44)&65535
    if tag == 65535:
        return empty
    kind,_,p = cache.tags[tag]
    if kind != 'fog ':
        raise ValueError('invalid fog palette')
    density,_,distance,_,depth,_,_,shift,r,g,b = struct.unpack_from('<11f',cache.data,p+88)
    if ref < 0 and cache.u32(p)&1:
        d -= shift
    return [y,x,z,d*M,r,g,b,density,distance*M,depth*M]


def compile_world(section, cache, scenario, live_nodes=None):
    p = section.pointer(0,648)
    tree = partition(section,p)
    skies = []
    for entry in cache.array(scenario+48,16):
        tag = cache.u32(entry+12)&65535
        skies.append(cache.tags[tag][2] if tag != 65535 else None)
    zones = []
    volumes = []
    active = Counter()
    for cluster in section.records(p+308,104):
        sky,fog,_,_,weather = struct.unpack_from('<5h',section.raw,cluster)
        volumes.append(fog_volume(section,cache,p,fog))
        selected = skies[max(0,sky)] if skies else None
        zones.append([*atmosphere(cache,selected,sky>=0),sky+1,weather+1])
        if sky >= 0:
            active[sky] += 1
    rotations = []
    suns = []
    for i, _ in active.most_common():
        sky = skies[i]
        if sky is None:
            continue
        for source in cache.array(sky+196,116):
            red,green,blue,power = struct.unpack_from('<4f',cache.data,source+80)
            yaw,pitch = struct.unpack_from('<2f',cache.data,source+104)
            if power > 0:
                suns.append([i+1,yaw,pitch,red,green,blue,power])
        model = cache.u32(sky+12)&65535
        if model != 65535:
            halo_environment.append_sky(section.root,section.out,section.rows[model]['file'],i+1)
            rotations.extend(sky_motion(section,i+1,cache.u32(sky+28)&65535) or [])
    meshes = {}
    lights = []
    emitters = list(weather_systems(section,cache,p))
    placed = 0
    for definition,obj,name,point,angles in scenery(cache,scenario):
        position = point[[1,0,2]]*M
        # Live visibility is decided by the simulation. Reserve even placements
        # whose origins fall outside a BSP leaf (e.g. partially buried props).
        if live_nodes is None and zone_at(tree,position) < 0:
            continue
        model = cache.u32(obj+52)&65535
        matrix = transform(point,angles)
        markers = {}
        if model != 65535:
            if model not in meshes:
                meshes[model] = add_mesh(section,model,cache)
            mesh, markers = meshes[model]
            node = section.out.add('nodes', {'name':name,'mesh':mesh,'matrix':matrix})
            section.out.doc['scenes'][0]['nodes'].append(node)
            if live_nodes is not None:
                # Bind the existing placement, not a second copy of its mesh.
                live_nodes[node] = definition
            placed += 1
        for att in cache.array(obj+320,72):
            tag = cache.u32(att+12)&65535
            if tag == 65535:
                continue
            kind,_,offset = cache.tags[tag]
            key = cache.name(att+16).casefold()
            for marker in markers.get(key, ([0,0,0,1],)):
                x,y,z,_ = np.array(matrix).reshape(4,4).T @ marker
                origin = [-z,x,y]
                if kind == 'ligh':
                    lights.append(light(cache,offset,origin))
                elif kind == 'effe':
                    emitters.extend(effects(section,cache,offset,origin))
                elif kind == 'pctl':
                    emitters.extend(particle_system(section,cache,offset,origin))
    lights = [item for item in lights if item]
    emitters = [e for e in emitters if e]
    world = {'planes':tree,'zones':zones,'lights':lights,'particles':emitters,'rotation':rotations,'suns':suns}
    if any(v[7]>0 for v in volumes):
        world['volumes'] = volumes
    for label, records in world.items():
        stream(section.out,label,records)
    return {'placements':placed,'models':len(meshes),'skies':len(active),
            **{label:len(rows) for label,rows in world.items()}}
