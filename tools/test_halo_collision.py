import hashlib
import struct
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

if __package__:
    from . import halo_collision, halo_levels
else:
    import halo_collision
    import halo_levels


def triangle(base):
    raw = bytearray(2048)
    struct.pack_into('<I16x4s', raw, 0, base + 24, b'psbs')
    struct.pack_into('<II', raw, 24 + 164, 1, base + 672)
    struct.pack_into('<I2xh', raw, 672 + 12, 0x12340000, 7)
    struct.pack_into('<II', raw, 24 + 176, 1, base + 692)
    leaf = -(1 << 31)
    blocks = [
        ('<Iii', [(0, -1, leaf)]), ('<4f', [(0, 0, 1, 0)]),
        ('<Hhi', [(0, 1, 0)]), ('<Ii', [(0, 0)]),
        ('<3fii', [(1, 0, 0, -1, leaf)]), ('<IiBBh', [(0, 0, 0, 255, 0)]),
        ('<6i', [(i, (i+1)%3, (i+1)%3, -1, 0, -1) for i in range(3)]),
        ('<3fi', [(0, 0, 0, 0), (1, 0, 0, 1), (0, 1, 0, 2)]),
    ]
    cursor = 788
    for i, (fmt, rows) in enumerate(blocks):
        struct.pack_into('<II', raw, 692 + 12*i, len(rows), base + cursor)
        for row in rows:
            struct.pack_into(fmt, raw, cursor, *row)
            cursor += struct.calcsize(fmt)
    cache = SimpleNamespace(data=bytearray(struct.pack('<III', 12, len(raw), base)) + raw)
    return halo_levels.Section(cache, 0, [{'type': 'senv', 'path': 'stone'}], None)


class CollisionTest(unittest.TestCase):
    def test_relocation_and_readback(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp)
            a, = halo_collision.export(triangle(0x10000), output, 'a')
            b, = halo_collision.export(triangle(0x80000000), output, 'b')
            data = (output / a['file']).read_bytes()
            self.assertEqual(data, (output / b['file']).read_bytes())
            self.assertEqual(a['sha256'], hashlib.sha256(data).hexdigest())
            self.assertEqual(a['shaders'], [{'type': 'senv', 'path': 'stone'}])
        tables = halo_collision.read(data)
        self.assertEqual(struct.unpack('<h', tables['materials']), (7,))
        self.assertEqual(struct.unpack_from('<3fi', tables['vertices'], 32), (0, 1, 0, 2))
        for bad in (data[:4], data[:-1], data + b'x', b'xxxx' + data[4:]):
            with self.assertRaises(ValueError):
                halo_collision.read(bad)

    def test_bad_pointer_and_bad_child(self):
        with tempfile.TemporaryDirectory() as tmp:
            for offset, value in [(696, 0), (792, 2)]:
                section = triangle(0x10000)
                struct.pack_into('<I', section.raw, offset, value)
                with self.assertRaises(ValueError):
                    halo_collision.export(section, Path(tmp), 'bad')
            self.assertFalse(list(Path(tmp).iterdir()))
