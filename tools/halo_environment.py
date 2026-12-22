"""Compile environment effects into optional, engine-neutral GLB material streams."""
from collections import Counter

if __package__:
    from . import halo_preview
else:
    import halo_preview


def dominant_sky(raw, clusters):
    # No runtime cluster visibility system yet: choose the most common visible sky.
    counts = Counter(int.from_bytes(raw[p:p+2], 'little', signed=True) for p in clusters)
    return next((i for i, _ in counts.most_common() if i >= 0), None)


def append_sky(root, out, filename, sky_id=1):
    """Copy only static mesh streams. The sky follows the camera, not a skin."""
    sky = halo_preview.load(halo_preview.object_file(root, filename))
    views = {}
    accessors = {}

    def view(index):
        if index not in views:
            item = sky.doc['bufferViews'][index]
            start = item['byteOffset']
            views[index] = out.view(sky.binary[start:start+item['byteLength']])
        return views[index]

    def accessor(index):
        if index not in accessors:
            item = sky.doc['accessors'][index]
            accessors[index] = out.add('accessors', {**item, 'bufferView': view(item['bufferView'])})
        return accessors[index]

    materials = []
    for mat in sky.doc['materials']:
        params = mat['extras']['halo']
        kind = params['class']
        attrs = params['parameters'][kind+'_attrs']
        base = mat['pbrMetallicRoughness'].get('baseColorTexture')
        if base:
            tex = sky.doc['textures'][base['index']]
            img = sky.doc['images'][tex['source']]
            if out.ktx2 is not None:
                base['index'] = halo_preview.source_texture(root, out, (params['preview'],))
            else:
                source = out.add('images', {**img, 'bufferView': view(img['bufferView'])})
                base['index'] = out.add('textures', {'source': source})
        if kind in ('schi', 'sotr'):
            halo_preview.transparent(out, mat, kind, attrs)
        halo_preview.surface(out, mat, 'sky', [sky_id])
        halo_preview.effects(root, out, mat, params, {})
        materials.append(out.add('materials', mat))
    for primitive in sky.doc['meshes'][0]['primitives']:
        attrs = {k: accessor(v) for k,v in primitive['attributes'].items()
                 if k in ('POSITION','NORMAL','TEXCOORD_0')}
        out.doc['meshes'][0]['primitives'].append({'attributes': attrs,
            'indices': accessor(primitive['indices']), 'material': materials[primitive['material']]})
