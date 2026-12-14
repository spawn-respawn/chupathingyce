"""Pointer-free collision BSP sidecars. Source axes and world units are intentional."""
import hashlib
import math
import struct

# Order matches collision_bsp_definitions.h. No tag_block headers survive.
TABLES = {
    'nodes': '<Iii', 'planes': '<4f', 'leaves': '<Hhi', 'references': '<Ii',
    'nodes2d': '<3fii', 'surfaces': '<IiBBh', 'edges': '<6i', 'vertices': '<3fi',
    'materials': '<h',
}
HEADER = struct.Struct('<4sI9I')


def read(data):
    """Validate a standalone v1 file and return zero-copy table views."""
    if len(data) < HEADER.size:
        raise ValueError('short collision header')
    magic, version, *counts = HEADER.unpack_from(data)
    if magic != b'CBSP' or version != 1:
        raise ValueError('unsupported collision format')
    tables = {}
    offset = HEADER.size
    for (name, fmt), count in zip(TABLES.items(), counts, strict=True):
        end = offset + count * struct.calcsize(fmt)
        if end > len(data):
            raise ValueError(f'truncated collision {name}')
        tables[name] = memoryview(data)[offset:end]
        offset = end
    if offset != len(data):
        raise ValueError('trailing collision data')
    validate(tables, dict(zip(TABLES, counts, strict=True)))
    return tables


def validate(tables, counts):
    def rows(name):
        return struct.iter_unpack(TABLES[name], tables[name])

    def index(name, value):
        if not 0 <= value < counts[name]:
            raise ValueError(f'invalid collision {name} index: {value}')

    def child(value, nodes, leaves):
        if value != -1:
            index(leaves if value < 0 else nodes, value & 0x7fffffff)

    for plane, back, front in rows('nodes'):
        index('planes', plane)
        for branch in (back, front):
            child(branch, 'nodes', 'leaves')
    for _, count, first in rows('leaves'):
        if count < 0 or (count and (first < 0 or first + count > counts['references'])):
            raise ValueError('invalid collision leaf range')
    for plane, root in rows('references'):
        index('planes', plane & 0x7fffffff)
        child(root, 'nodes2d', 'surfaces')
    for name, width in [('planes', 4), ('nodes2d', 3), ('vertices', 3)]:
        for row in rows(name):
            if not all(map(math.isfinite, row[:width])):
                raise ValueError(f'nonfinite collision {name}')
    for _, _, _, back, front in rows('nodes2d'):
        for branch in (back, front):
            child(branch, 'nodes2d', 'surfaces')
    for plane, first, _, _, material in rows('surfaces'):
        index('planes', plane & 0x7fffffff)
        index('edges', first)
        if material != -1:
            index('materials', material)
    for a, b, forward, reverse, left, right in rows('edges'):
        index('vertices', a)
        index('vertices', b)
        for edge, surface in ((forward, left), (reverse, right)):
            if surface != -1:
                index('surfaces', surface)
                index('edges', edge)
    for _, _, _, edge in rows('vertices'):
        if edge != -1:
            index('edges', edge)


def export(section, output, stem):
    root = section.pointer(0, 648)
    materials = bytearray()
    shaders = []
    for record in section.records(root + 164, 20):
        materials.extend(section.raw[record + 18:record + 20])
        tag = section.u32(record + 12)
        if tag == 0xffffffff:
            shaders.append(None)
            continue
        slot = tag & 0xffff
        if slot >= len(section.rows):
            raise ValueError('invalid collision shader')
        row = section.rows[slot]
        shaders.append({'type': row['type'], 'path': row['path']})

    files = []
    for i, bsp in enumerate(section.records(root + 176, 96)):
        data = encode(section.raw, section.records, bsp, materials)
        filename = f'{stem}-{i:02}.cbsp'
        with (output / filename).open('xb') as stream:
            stream.write(data)
        files.append({'file': filename, 'sha256': hashlib.sha256(data).hexdigest(),
                      'shaders': shaders})
    return files


def encode(raw, records_at, bsp, materials):
    """CBSP uses the same eight geometry arrays for static and node-local hulls."""
    counts, chunks = [], []
    for j, fmt in enumerate(list(TABLES.values())[:-1]):
        records = records_at(bsp + 12*j, struct.calcsize(fmt))
        counts.append(len(records))
        chunks.append(raw[records.start:records.stop])
    header = HEADER.pack(b'CBSP', 1, *counts, len(materials)//2)
    data = b''.join([header, *chunks, materials])
    read(data)
    return data
