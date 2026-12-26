"""Generate the compact Blood v5 object-schema descriptor table.

Development helper; consumes reclaimer descriptors from the configured Python
environment and writes games/halo/assets/media/v5/object_schema.inc.
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import halo_visuals  # noqa: E402

KINDS = ['bipd', 'weap', 'vehi', 'scen', 'mach', 'ctrl', 'lifi', 'coll']
STORE = {k: k[::-1].encode('latin1') for k in KINDS}
TYPES = {
    'Float': 1, 'FlFloat': 1, 'SInt8': 2, 'SInt16': 4, 'FlSInt16': 4,
    'SInt32': 6, 'UInt32': 7, 'StrLatin1': 15, 'TagRef': 8,
}
ENUM_TYPES = {'SEnum16', 'FlSEnum16'}
FLAG_TYPES = {'Bool8': (11, 1), 'Bool16': (12, 2), 'Bool32': (13, 4)}


def generate():
    strings = bytearray()
    string_offsets = {}

    def intern(value):
        if value in string_offsets:
            return string_offsets[value]
        off = len(strings)
        strings.extend(value.encode('utf8') + b'\0')
        string_offsets[value] = off
        return off

    enum_map, enum_tables, enum_symbols = {}, [], []
    flag_map, flag_tables, flag_symbols = {}, [], []

    def enum_table(ch):
        nm, vm = ch.get('NAME_MAP'), ch.get('VALUE_MAP')
        if not nm or not vm:
            return None
        index_name = {v: k for k, v in nm.items()}
        raw_name = {}
        for raw, index in vm.items():
            raw_name[int(raw)] = str(index_name.get(index, index))
        items = tuple(sorted(raw_name.items()))
        if items in enum_map:
            return enum_map[items]
        eid = len(enum_tables)
        enum_map[items] = eid
        start = len(enum_symbols)
        enum_symbols.extend((intern(name), raw) for raw, name in items)
        enum_tables.append((start, len(items)))
        return eid

    def flag_table(ch):
        nm, vm = ch.get('NAME_MAP'), ch.get('VALUE_MAP')
        if not nm:
            return None
        index_mask = {v: k for k, v in (vm or {}).items()}
        items = tuple((str(name), int(index_mask.get(index, 1 << index)))
                      for name, index in nm.items())
        if items in flag_map:
            return flag_map[items]
        fid = len(flag_tables)
        flag_map[items] = fid
        start = len(flag_symbols)
        flag_symbols.extend((intern(name), mask) for name, mask in items)
        flag_tables.append((start, len(items)))
        return fid

    def child_fields(d):
        nm, offsets = d.get('NAME_MAP') or {}, d.get('ATTR_OFFS') or ()
        rev = {v: k for k, v in nm.items()}
        result = []
        for index, name in sorted(rev.items()):
            if not isinstance(index, int):
                continue
            child = d.get(index)
            if isinstance(child, dict):
                result.append((name, offsets[index], child))
        return result

    defs, def_ids = [], {}

    def definition(d, name=''):
        key = id(d)
        if key in def_ids:
            return def_ids[key]
        did = len(defs)
        def_ids[key] = did
        defs.append(None)
        fields = []
        for field_name, offset, ch in child_fields(d):
            ft = ch.get('TYPE')
            tname = ft.name if ft else None
            if tname in ('Struct', 'QuickStruct'):
                fields.append((field_name, offset, 10, definition(ch), 0))
            elif tname == 'Reflexive':
                sub = ch['STEPTREE']['SUB_STRUCT']
                fields.append((field_name, offset, 9, definition(sub), 0))
            elif tname in ENUM_TYPES:
                eid = enum_table(ch)
                if eid is not None:
                    fields.append((field_name, offset, 14, eid, 0))
                else:
                    fields.append((field_name, offset, 4, 0, 0))
            elif tname in FLAG_TYPES:
                code, _ = FLAG_TYPES[tname]
                fields.append((field_name, offset, code, flag_table(ch), 0))
            elif tname in TYPES:
                code = TYPES[tname]
                aux = int(ch.get('SIZE')) if code == 15 else 0
                if field_name == 'tag_index' and code == 7:
                    code = 16
                fields.append((field_name, offset, code, aux, 0))
            else:
                raise ValueError(f'unsupported schema type {tname}: {field_name}')
        size = int(d.get('SIZE'))
        defs[did] = {'name': name or d.get('NAME', ''), 'size': size, 'fields': fields}
        return did

    roots = [definition(halo_visuals.descriptor(kind), kind) for kind in KINDS]
    coll = halo_visuals.descriptor('coll')
    node_def = None
    for field_name, _, ch in child_fields(coll):
        if field_name == 'nodes':
            node_def = def_ids[id(ch['STEPTREE']['SUB_STRUCT'])]
            break
    if node_def is None:
        raise ValueError('collision node definition is missing')
    defs[node_def]['fields'].append(('bsps', 0, 17, 0, 0))
    for item in defs:
        item['fields'].sort(key=lambda field: field[0])

    fields, defs_meta = [], []
    for item in defs:
        start = len(fields)
        for field_name, offset, code, aux, extra in item['fields']:
            fields.append((intern(field_name), offset, code, aux, extra))
        defs_meta.append((intern(item['name']), item['size'], start, len(item['fields'])))

    output = bytearray(struct.pack(
        '<9I', 0x4843534f, 1, len(KINDS), len(defs), len(fields),
        len(enum_tables), len(enum_symbols), len(flag_tables), len(flag_symbols)))
    for kind, root in zip(KINDS, roots):
        output.extend(STORE[kind] + struct.pack('<I', root))
    for row in defs_meta:
        output.extend(struct.pack('<4I', *row))
    for row in fields:
        output.extend(struct.pack('<5I', *row))
    for start, count in enum_tables:
        output.extend(struct.pack('<2I', start, count))
    for name, raw in enum_symbols:
        output.extend(struct.pack('<Ii', name, raw))
    for start, count in flag_tables:
        output.extend(struct.pack('<2I', start, count))
    for name, mask in flag_symbols:
        output.extend(struct.pack('<2I', name, mask))
    output.extend(strings)
    return bytes(output)


def emit_c(data):
    lines = ['/* Generated by tools/object_schema.py; do not edit. */',
             f'static const unsigned char chupa_object_schema[{len(data)}] = {{']
    for i in range(0, len(data), 16):
        lines.append('    ' + ', '.join(str(v) for v in data[i:i + 16]) + ',')
    lines.append('};')
    return '\n'.join(lines) + '\n'


if __name__ == '__main__':
    data = generate()
    target = ROOT / 'games/halo/assets/media/v5/object_schema.inc'
    target.write_text(emit_c(data))
    print(f'{len(data)} bytes -> {target.relative_to(ROOT)}')
