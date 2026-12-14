"""Visual asset decoding for stock Xbox caches; inputs are trusted local copies."""
import io
import json
import struct
from functools import lru_cache
from importlib import import_module
from types import SimpleNamespace
from typing import Any

import numpy as np
from PIL import Image
from reclaimer.animation.serialization import (
    deserialize_compressed_frame_data,
    deserialize_frame_data,
    deserialize_frame_info,
)
from reclaimer.bitmaps.p8_palette import HALO_P8_PALETTE
from supyr_struct.buffer import BytesBuffer
from supyr_struct.field_types import FieldType

if __package__:
    from . import halo_glb as glb
else:
    import halo_glb as glb

OBJECTS = ('bipd', 'weap', 'vehi', 'scen', 'mach', 'ctrl', 'lifi', 'coll')
SHADERS = ('soso', 'senv', 'schi', 'sotr', 'sgla', 'smet', 'spla', 'swat')


@lru_cache
def descriptor(kind):
    if kind not in (*SHADERS, *OBJECTS, 'antr', 'itmc', 'proj', 'jpt_'):
        raise ValueError('unknown visual definition')
    return import_module('reclaimer.hek.defs.' + kind).get().descriptor[1]


class Visuals:
    def __init__(self, cache):
        self.cache = cache
        self.raw = BytesBuffer(cache.data)
        self.converter = SimpleNamespace(v_ptr_to_f_ptr=lambda ptr: (ptr & 0xffffffff) - cache.base)
        self.manager = SimpleNamespace(get_tag_index_ref=lambda _: None)

    def parse(self, kind, offset):
        desc = descriptor(kind)
        result: list[Any] = [None]
        with FieldType.force_little:
            desc['TYPE'].parser(desc, parent=result, attr_index=0, rawdata=self.raw, offset=offset,
                                map_pointer_converter=self.converter, tag_index_manager=self.manager)
        return result[0]

    def parameters(self, value, textures):
        """Discard runtime addresses, keep named shader fields and stable asset links."""
        if hasattr(value, 'tag_class'):
            index = value.id & 65535
            if index == 65535:
                return None
            kind, name, _ = self.cache.tags[index]
            ref = {'type': kind, 'path': name}
            if index in textures:
                ref['images'] = textures[index]
            return ref
        if hasattr(value, 'STEPTREE'):
            return [self.parameters(item, textures) for item in value.STEPTREE]
        if hasattr(value, 'NAME_MAP') and not hasattr(value, 'data'):
            return {item: self.parameters(value[i], textures) for item, i in value.NAME_MAP.items()
                    if isinstance(i, int) and i < len(value)}
        if hasattr(value, 'enum_name'):
            return {'name': value.enum_name, 'value': value.data}
        if hasattr(value, 'data'):
            return {'bits': value.data, 'enabled': [k for k in value.NAME_MAP if getattr(value, k)]}
        if isinstance(value, (bytes, bytearray)):
            return value.hex()
        return value

    def shader(self, kind, offset, textures):
        block = self.parse(kind, offset)
        attrs = block[1]
        scale = (1, 1)
        if kind == 'soso':
            refs = [attrs.maps.diffuse_map]
            scale = attrs.maps.map_u_scale, attrs.maps.map_v_scale
        elif kind == 'senv':
            refs = [attrs.diffuse.base_map]
        elif kind in ('schi', 'sotr'):
            maps = attrs.maps.STEPTREE
            refs = [stage.bitmap for stage in maps]
            if maps:
                scale = maps[0].map_u_scale, maps[0].map_v_scale
        elif kind == 'sgla':
            refs = [attrs.diffuse_properties.map, attrs.background_tint_properties.map]
        elif kind == 'smet':
            refs = [attrs.meter_shader.map]
        elif kind == 'spla':
            refs = [attrs.primary_noise_map.noise_map]
        else:
            refs = [attrs.water_shader.base_map]
        primary = next((textures[r.id & 65535][0]['files'][0] for r in refs
                        if r.id & 65535 in textures), None)
        return {'class': kind, 'parameters': self.parameters(block, textures),
                'preview': primary, 'scale': scale}

    def bitmap(self, offset, save):
        images = []
        for b in self.cache.array(offset+96, 48):
            w, h, depth, kind, fmt, flags = struct.unpack_from('<6H', self.raw, b+4)
            start, size = struct.unpack_from('<II', self.raw, b+24)
            if not size or start+size > len(self.raw) or not 0 < w*h*depth <= 16777216:
                raise ValueError('invalid bitmap extent')
            if kind not in (0, 1, 2) or (kind != 1 and depth != 1):
                raise ValueError('invalid image type')
            faces = 6 if kind == 2 else 1
            if size % faces:
                raise ValueError('unaligned cube faces')
            files = []
            for face in range(faces):
                pos = start + face * (size//faces)
                raw = self.raw[pos:pos+size//faces]
                for png in decode(raw, w, h, depth, fmt, flags):
                    files.append(save(png))
            images.append({'type': ('2d', 'volume', 'cube')[kind], 'format': fmt,
                           'width': w, 'height': h, 'files': files})
        if not images:
            raise ValueError('no images')
        return images


def encode(doc):
    return json.dumps(doc, indent=2, allow_nan=False).encode()


def decode(raw, w, h, depth, fmt, flags):
    if fmt in (14, 15, 16):
        if depth != 1:
            raise ValueError('compressed volume')
        yield glb.encode_png({14:'dxt1', 15:'dxt3', 16:'dxt5'}[fmt], (w,h), raw)
        return
    stride = {0:1, 1:1, 2:1, 3:2, 6:2, 8:2, 9:2, 10:4, 11:4, 17:1}.get(fmt)
    if not stride:
        raise ValueError(f'unknown pixel format {fmt}')
    pixels = np.frombuffer(raw, dtype=f'<u{stride}', count=w*h*depth)
    if flags & 8:
        # Interleave only axes that still have address bits, including volume Z.
        if any(n & (n-1) for n in (w,h,depth)):
            raise ValueError('invalid Morton dimensions')
        z, y, x = np.ogrid[:depth, :h, :w]
        addresses = np.zeros((depth,h,w), dtype=np.uint32)
        shift = 0
        for bit in range(max(w,h,depth).bit_length()-1):
            for axis, length in ((x,w), (y,h), (z,depth)):
                if 1 << bit < length:
                    addresses |= (((axis >> bit) & 1) << shift).astype(np.uint32)
                    shift += 1
        pixels = pixels[addresses]
    for layer in pixels.reshape(depth,h,w):
        rgba = np.full((h,w,4), 255, dtype=np.uint8)
        if fmt == 17:
            palette = np.frombuffer(HALO_P8_PALETTE.p8_palette_32bit, np.uint8).reshape(256,4)
            rgba = palette[layer][..., [1,2,3,0]]
        elif fmt <= 3:
            if fmt:
                rgba[..., :3] = (layer & 255)[..., None]
            if fmt != 1:
                rgba[..., 3] = layer >> (8 if fmt == 3 else 0)
        else:
            widths = {6:(5,6,5,0), 8:(5,5,5,1), 9:(4,4,4,4),
                      10:(8,8,8,0), 11:(8,8,8,8)}[fmt]
            shift = 0
            for channel, bits in zip((2,1,0,3), widths, strict=True):
                if bits:
                    mask = (1 << bits)-1
                    rgba[..., channel] = ((layer >> shift) & mask)*255//mask
                    shift += bits
        buf = io.BytesIO()
        Image.fromarray(rgba).save(buf, 'PNG', compress_level=2)
        yield buf.getvalue()


def animation(out, anim):
    if not 0 < anim.frame_count <= 16384 or not 0 < anim.node_count <= 64:
        raise ValueError('invalid animation dimensions')
    frames = (deserialize_compressed_frame_data(anim)[1] if anim.flags.compressed_data
              else deserialize_frame_data(anim, endian='<'))
    info = deserialize_frame_info(anim, endian='<')
    meta = {'type': anim.type.enum_name, 'loopFrame': anim.loop_frame_index,
            'worldRelative': bool(anim.flags.world_relative), 'fps': 30}
    if anim.frame_info.size:
        meta['rootDeltas'] = [[s.dx*glb.METERS/100, s.dz*glb.METERS/100,
                              -s.dy*glb.METERS/100, s.dyaw] for s in info]
    clip = {'name': anim.name, 'channels': [], 'samplers': [], 'extras': meta}
    time = np.arange(len(frames), dtype=np.float32)/30
    times = out.accessor(time, 'SCALAR')
    out.doc['accessors'][times].update(min=[0], max=[float(time[-1])])
    for i in range(anim.node_count):
        states = [frame[i] for frame in frames]
        tracks = {'translation': np.array([[s.pos_x,s.pos_z,-s.pos_y] for s in states])*glb.METERS/100,
                  'rotation': np.array([[s.rot_i,s.rot_k,-s.rot_j,s.rot_w] for s in states]),
                  'scale': np.array([[s.scale]*3 for s in states])}
        for path, values in tracks.items():
            if path == 'rotation':
                signs = np.where((values[:-1]*values[1:]).sum(axis=1)<0, -1, 1)
                values[1:] *= np.cumprod(signs)[:,None]
            constant = (i != 0 or path != 'translation') and np.all(values == values[0])
            data = out.accessor(values[:1] if constant else values, 'VEC4' if path == 'rotation' else 'VEC3')
            clip['channels'].append({'target': {'node': i, 'path': path}, 'sampler': len(clip['samplers'])})
            clip['samplers'].append({'input': 0 if constant else times, 'output': data})
    out.add('animations', clip)


def library(block):
    out = glb.Glb()
    del out.doc['meshes']
    out.accessor([0], 'SCALAR')
    out.doc['accessors'][0].update(min=[0], max=[0])
    nodes = block.nodes.STEPTREE
    clips = block.animations.STEPTREE
    count = max([len(nodes), *(a.node_count for a in clips)])
    for i in range(count):
        out.add('nodes', {'name': nodes[i].name if i < len(nodes) else f'joint_{i}'})
    for i in range(count):
        parent = nodes[i].parent_node_index if i < len(nodes) else -1
        # Compiled Xbox roots can refer to themselves instead of -1.
        if parent == i or parent < 0:
            out.doc['scenes'][0]['nodes'].append(i)
        else:
            out.doc['nodes'][parent].setdefault('children', []).append(i)
    for clip in clips:
        animation(out, clip)
    if not clips:
        raise ValueError('empty animation library')
    return out.finish()
