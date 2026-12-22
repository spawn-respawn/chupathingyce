"""Round trip generated HEK tags; no game files needed."""
import io
import json
import struct
import tempfile
import unittest
import zlib
from pathlib import Path
from types import SimpleNamespace

try:
    if __package__:
        from . import (
            halo_environment,
            halo_levels,
            halo_maps,
            halo_preview,
            halo_visuals,
        )
        from . import halo_glb as converter
    else:
        import halo_environment
        import halo_glb as converter
        import halo_levels
        import halo_maps
        import halo_preview
        import halo_visuals
except ModuleNotFoundError as exc:
    if exc.name not in ('numpy', 'PIL', 'reclaimer'):
        raise
    raise unittest.SkipTest('install tools/requirements-halo-glb.txt for export tests') from exc


def add(block):
    block.STEPTREE.append()
    return block.STEPTREE[-1]


def fixture(root):
    bitmap = converter.bitm_def.build()
    data = bitmap.data.tagdata
    image = add(data.bitmaps)
    image.width = image.height = image.depth = 1
    image.format.set_to('a8r8g8b8')
    data.processed_pixel_data.data = bytearray([10, 20, 30, 255])
    bitmap.serialize(temp=False, filepath=root / 'color.bitmap')
    shader = converter.soso_def.build()
    shader.data.tagdata.soso_attrs.maps.diffuse_map.filepath = 'COLOR'
    shader.serialize(temp=False, filepath=root / 'paint.shader_model')
    for suffix, definition in converter.MODELS.items():
        tag = definition.build()
        model = tag.data.tagdata
        joint = add(model.nodes)
        joint.name = 'root'
        joint.parent_node = -1
        joint.rotation[:] = [0., 0., 0., 1.]
        joint.translation[:] = [0., 0., 1.]
        ref = add(model.shaders).shader
        ref.tag_class.set_to('shader_model')
        ref.filepath = 'paint'
        add(add(model.regions).permutations).superhigh_geometry_block = 0
        part = add(add(model.geometries).parts)
        part.shader_index = 0
        for x, y in ((0., 0.), (0., 1.), (1., 0.), (1., 1.)):
            if suffix == '.model':
                v = add(part.compressed_vertices)
                v[:] = [x, y, 0., 511 << 22, 0, 0, int(x*32767), int(y*32767), 0, -3, 32767]
            else:
                v = add(part.uncompressed_vertices)
                v[:] = [x, y, 0., 0., 0., 1., *([0.] * 6), x, y, 0, -1, 1., 0.]
        add(part.triangles)[:] = [0, 1, 2]
        add(part.triangles)[:] = [3, -1, -1]
        tag.serialize(temp=False, filepath=root / ('quad' + suffix))


class ExportTest(unittest.TestCase):
    def test_ktx2_authored_mips(self):
        record = bytearray(48)
        struct.pack_into('<6H', record, 4, 2, 2, 1, 2, 11, 0)
        struct.pack_into('<H', record, 20, 1)
        struct.pack_into('<II', record, 24, 48, 120)
        for face in range(6):
            record.extend(bytes([0, 0, face, 255])*4 + bytes([0, 0, 10+face, 255]))
        data = halo_visuals.Visuals(SimpleNamespace(data=bytes(record))).ktx2(0)
        self.assertEqual(struct.unpack_from('<II', data, 36), (6, 2))
        self.assertEqual(struct.unpack_from('<6Q', data, 80), (244, 96, 96, 220, 24, 24))
        self.assertEqual(data[220:244:4], bytes(range(10, 16)))
        self.assertEqual(data[244::16], bytes(range(6)))

    def test_ktx2_dxt_tail(self):
        record = bytearray(48)
        struct.pack_into('<6H', record, 4, 8, 4, 1, 0, 14, 3)
        struct.pack_into('<H', record, 20, 3)
        # 8x4, 4x2; no 2x1 or 1x1 blocks despite the tag count.
        struct.pack_into('<II', record, 24, 48, 24)
        blocks = bytes.fromhex('00f8000000000000')*2 + bytes.fromhex('e007000000000000')
        data = halo_visuals.Visuals(SimpleNamespace(data=bytes(record)+blocks)).ktx2(0)
        self.assertEqual(struct.unpack_from('<I', data, 40)[0], 2)
        self.assertEqual(data[220:252], bytes([0, 255, 0, 255])*8)
        self.assertEqual(data[252:], bytes([255, 0, 0, 255])*32)
        bc = halo_visuals.Visuals(SimpleNamespace(data=bytes(record)+blocks)).ktx2(0, bc1=True)
        self.assertEqual(struct.unpack_from('<I', bc, 12)[0], 133)
        self.assertEqual(struct.unpack_from('<6Q', bc, 80), (184, 16, 16, 176, 8, 8))
        self.assertEqual(bc[176:], blocks[16:]+blocks[:16])

    def test_visual_formats(self):
        def pixels(raw, fmt, width=1, height=1, depth=1, flags=0):
            data = halo_visuals.decode(raw, width, height, depth, fmt, flags)
            return [list(struct.iter_unpack('4B', converter.Image.open(io.BytesIO(png)).tobytes()))
                    for png in data]

        cases = [(0, b'\x12', (255,255,255,18)), (1, b'\x34', (52,52,52,255)),
                 (2, b'\x56', (86,86,86,86)), (3, b'\x12\x34', (18,18,18,52)),
                 (6, b'\x00\xf8', (255,0,0,255)), (8, b'\x1f\x80', (0,0,255,255)),
                 (9, b'\x23\xf1', (17,34,51,255)), (10, b'\x01\x02\x03\x04', (3,2,1,255)),
                 (11, b'\x01\x02\x03\x04', (3,2,1,4))]
        for fmt, raw, expected in cases:
            self.assertEqual(pixels(raw, fmt), [[expected]])
        self.assertEqual(len(pixels(bytes(1), 17)[0][0]), 4)
        volume = pixels(bytes(range(16)), 1, 4, 2, 2, 8)
        self.assertEqual([[p[0] for p in layer] for layer in volume],
                         [[0,1,8,9,2,3,10,11], [4,5,12,13,6,7,14,15]])
        with self.assertRaises(ValueError):
            pixels(b'\0', 6)

    def test_animation_library(self):
        from reclaimer.hek.defs.antr import antr_def
        block = antr_def.build().data.tagdata
        node = add(block.nodes)
        node.name = 'root'
        node.parent_node_index = 0  # Xbox self-parent sentinel
        clip = add(block.animations)
        clip.name = 'move'
        clip.node_count = 1
        clip.frame_count = 2
        clip.frame_size = 12
        clip.trans_flags0 = 1
        clip.default_data.data = bytearray(struct.pack('<4hf', 0, 0, 0, 32767, 1))
        clip.frame_data.data = bytearray(struct.pack('<6f', 0,0,0, 1,2,3))
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'library.glb'
            path.write_bytes(halo_visuals.library(block))
            library = halo_preview.load(path)
        self.assertEqual(library.doc['scenes'][0]['nodes'], [0])
        self.assertNotIn('children', library.doc['nodes'][0])
        model = converter.Glb()
        converter.skeleton(model, [SimpleNamespace(name='other', parent_node=-1,
                                                   translation=[0,0,0], rotation=[0,0,0,1])])
        self.assertFalse(halo_preview.attach(model, library))
        model.doc['nodes'][0]['name'] = 'root'
        self.assertTrue(halo_preview.attach(model, library))
        sampler = model.doc['animations'][0]['samplers'][0]
        accessor = model.doc['accessors'][sampler['output']]
        offset = model.doc['bufferViews'][accessor['bufferView']]['byteOffset']
        frame = struct.unpack_from('<3f', model.binary, offset+12)
        for value, expected in zip(frame, (3.048, 9.144, -6.096), strict=True):
            self.assertAlmostEqual(value, expected, places=5)

    def test_combiner_alpha_register_banks(self):
        channel: dict[str, dict] = {f'input_{key}': {'input': {'value':index}, 'mapped_to': {'value':0}}
                   for key,index in zip('ABCD',(5,13,15,23),strict=True)}
        for key in ('output_AB','output_CD','output_AB_CD_mux_sum','output_mapping'):
            channel[key] = {'value':0}
        self.assertEqual(halo_preview.combiner_channel(channel)[:8:2], [5,13,15,23])
        self.assertEqual(halo_preview.combiner_channel(channel,alpha=True)[:8:2], [15,23,5,13])

    def test_environment(self):
        clusters = struct.pack('<5h', -1, -1, 1, 0, 1)
        self.assertEqual(halo_environment.dominant_sky(clusters, range(0,10,2)), 1)
        self.assertIsNone(halo_environment.dominant_sky(clusters, [0,2]))
        slide = {'function': {'name': 'slide'}, 'period': 2, 'scale': -1}
        self.assertEqual(halo_preview.motion({'u_animation': slide}), [-.5,0,0])
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            files = []
            for face in range(6):
                png = io.BytesIO()
                image = converter.Image.new('RGB', (2,2), (face,0,0))
                image.putpixel((0,0), (face,255,0))
                image.save(png, 'PNG')
                path = halo_maps.store(root, png.getvalue(), '.png')
                files.append(path.relative_to(root).as_posix())
            ref = {'images': [{'width': 2, 'height': 2, 'files': files}]}
            atlas = halo_preview.cube_atlas(root, ref)
            for i, face in enumerate((1,3,0,2,4,5)):
                corner = 0 if i == 5 else 1
                self.assertEqual(atlas.getpixel((2*(i%3)+corner, 2*(i//3)+corner)), (face,255,0))

    def test_bsp_section(self):
        # Nonzero file offset; descriptors and geometry use BSP-local virtual addresses.
        magic = 0x81000000
        section = bytearray(1400)
        struct.pack_into('<I16x4s', section, 0, magic+24, b'psbs')
        struct.pack_into('<II', section, 24+248, 1, magic+680)
        struct.pack_into('<II', section, 24+260, 1, magic+700)
        struct.pack_into('<3H', section, 680, 0,1,2)
        struct.pack_into('<II', section, 720, 1, magic+740)
        struct.pack_into('<I', section, 740+24, 1)
        for offset, descriptor, data in ((180, 1000, 1040), (200, 1020, 1140)):
            struct.pack_into('<I8xI', section, 740+offset, 3, magic+descriptor)
            struct.pack_into('<I', section, descriptor+4, magic+data)
        for i, (x,y) in enumerate(((0,0),(0,1),(1,0))):
            struct.pack_into('<3f3I2f', section, 1040+i*32, x,y,0,511<<22,0,0,x,y)
            struct.pack_into('<Ihh', section, 1140+i*8, 0, y*32767,x*32767)
        data = bytearray(struct.pack('<III', 12,len(section),magic)) + section
        cache = SimpleNamespace(data=data)
        rows = [{'images': [{'files': ['light']}]}]
        bsp = halo_levels.Section(cache, 0, rows, None)
        bsp.shaders[0] = ({'name':'test'}, (1,1))
        bsp.lightmaps['light'] = 0
        bsp.build()
        self.assertEqual(bsp.triangles, 1)
        self.assertEqual(bsp.out.doc['materials'][0]['occlusionTexture']['texCoord'], 1)
        primitive = bsp.out.doc['meshes'][0]['primitives'][0]
        uv = primitive['attributes']['TEXCOORD_1']
        offset = bsp.out.doc['bufferViews'][bsp.out.doc['accessors'][uv]['bufferView']]['byteOffset']
        self.assertEqual(struct.unpack_from('<6f', bsp.out.binary, offset), (0,0,1,0,0,1))
        struct.pack_into('<I', data, 12+1004, magic+len(section)-1)
        with self.assertRaises(ValueError):
            halo_levels.Section(cache, 0, rows, None).build()

    def test_map_copies(self):
        raw = bytearray(2304)
        raw[2044:2048] = b'toof'
        struct.pack_into('<4sIIII', raw, 0, b'daeh', 5, len(raw), 0, 2048)
        base = 0x803a6000
        struct.pack_into('<I8xI16x4s', raw, 2048, base+36, 1, b'sgat')
        struct.pack_into('<4s12xII', raw, 2084, b'rtsu', base+68, base+96)
        raw[2116:2123] = b'..\\test'
        struct.pack_into('<II', raw, 2144, 1, base+112)
        struct.pack_into('<I8xI', raw, 2160, 6, base+144)
        raw[2192:2198] = 'Hi\0'.encode('utf-16-le')
        packed = raw[:2048] + zlib.compress(raw[2048:])
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / 'maps'
            src.mkdir()
            out = Path(tmp) / 'library'
            for name in ('a.map', 'b.map'):
                (src / name).write_bytes(packed)
            halo_maps.export(src, out)
            halo_maps.browse(out)
            files = list(out.glob('objects/*/*.json'))
            self.assertEqual(len(files), 1)
            editable = out / 'editable/json/__/test.json'
            editable.write_text('[]', encoding='utf-8')
            self.assertEqual(json.loads(files[0].read_bytes()), ['Hi'])
            for folder in (src, out / 'source'):
                self.assertEqual((folder / 'a.map').read_bytes(), packed)
            with self.assertRaises(FileExistsError):
                halo_maps.export(src, out)
            with self.assertRaises(ValueError):
                halo_maps.export(src, src / 'nested')
            with self.assertRaises(ValueError):
                halo_maps.Cache(packed[:-4])

    def test_dxt(self):
        with tempfile.TemporaryDirectory() as tmp:
            for fmt in ('dxt1', 'dxt3', 'dxt5'):
                path = Path(tmp) / (fmt + '.bitmap')
                bitmap = converter.bitm_def.build()
                data = bitmap.data.tagdata
                image = add(data.bitmaps)
                image.width = image.height = 4
                image.depth = 1
                image.format.set_to(fmt)
                block = struct.pack('<HHI', 0xf800, 0, 0)
                data.processed_pixel_data.data = bytearray((b'' if fmt == 'dxt1' else bytes(8)) + block)
                bitmap.serialize(temp=False, filepath=path)
                png = converter.bitmap_png(path)
                self.assertEqual(converter.Image.open(io.BytesIO(png)).getpixel((0, 0)), (255, 0, 0))

    def test_side_by_side(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'tags'
            root.mkdir()
            fixture(root)
            (root / 'broken.model').write_bytes(b'bad')
            before = {p: p.read_bytes() for p in root.iterdir()}
            output = Path(tmp) / 'modern'
            report = converter.export(root, output)
            self.assertEqual(before, {p: p.read_bytes() for p in root.iterdir()})
            self.assertIn('error', report['broken.model'])
            for suffix in converter.MODELS:
                entry = report['quad' + suffix]
                self.assertIn('glb', entry, entry)
                self.check_glb((output / entry['glb']).read_bytes())
            with self.assertRaises(FileExistsError):
                converter.export(root, output)
            with self.assertRaises(ValueError):
                converter.export(root, root / 'out')

    def check_glb(self, data):
        magic, version, size, length, kind = struct.unpack_from('<4sIII4s', data)
        self.assertEqual((magic, version, size, kind), (b'glTF', 2, len(data), b'JSON'))
        doc = json.loads(data[20:20+length])

        def view(index):
            block = doc['bufferViews'][index]
            start = 28 + length + block['byteOffset']
            return data[start:start+block['byteLength']]

        def attribute(index):
            return view(doc['accessors'][index]['bufferView'])

        primitive = doc['meshes'][0]['primitives'][0]
        self.assertEqual(struct.unpack('<6H', attribute(primitive['indices'])), (0, 2, 1, 1, 2, 3))
        self.assertEqual(len(attribute(primitive['attributes']['POSITION'])), 4*12)
        matrix = attribute(doc['skins'][0]['inverseBindMatrices'])
        self.assertAlmostEqual(struct.unpack('<16f', matrix)[13], -3.048, places=5)
        png = view(doc['images'][0]['bufferView'])
        self.assertEqual(converter.Image.open(io.BytesIO(png)).getpixel((0, 0)), (30, 20, 10))


if __name__ == '__main__':
    unittest.main()
