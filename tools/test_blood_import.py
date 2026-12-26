"""Synthetic Xbox v5 conversion; no proprietary files or installed game required."""
import hashlib
import random
import struct
import subprocess
import tempfile
import unittest
import zlib
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / 'build'
IMPORT = BUILD / 'chupa-import'
REFERENCE = BUILD / 'chupa-import-reference'
BASE = 0x803A6000
PAYLOAD = b'abcdefghijklmno!'
BANKS = ('pixels', 'samples', 'structures', 'tags')


def put(data, pos, *values):
    struct.pack_into('<' + 'I' * len(values), data, pos, *values)


def fixture():
    tags = bytearray(2560)
    put(tags, 0, BASE + 36)
    put(tags, 12, 3)
    tags[32:36] = b'sgat'
    for i, (kind, offset) in enumerate(((b'mtib', 144), (b'!dns', 368), (b'rncs', 880))):
        entry = 36 + 32 * i
        tags[entry:entry+4] = kind
        put(tags, entry + 20, BASE + offset)
    put(tags, 144 + 96, 2, BASE + 256)
    put(tags, 256 + 24, 2056, 3)
    put(tags, 304 + 24, 2048, 2)
    put(tags, 368 + 152, 1, BASE + 536)
    put(tags, 536 + 60, 2, BASE + 608)
    put(tags, 608 + 64, 4, 0, 2060)
    put(tags, 732 + 64, 0, 0, 0xffffffff)  # unused sample: ignore offset
    put(tags, 880 + 1444, 1, BASE + 2336)
    put(tags, 2336, 2050, 6)
    return tags


def encode(tags, packed=False):
    header = bytearray(2048)
    header[:4], header[-4:] = b'daeh', b'toof'
    header[32:36] = b'test'
    put(header, 96, 0xffff0002, 0x89abcdef)
    body = PAYLOAD + tags
    put(header, 4, 5, 2048 + len(body), 0, 2048 + len(PAYLOAD), len(tags))
    return header + (zlib.compress(body) if packed else body)


@unittest.skipUnless(IMPORT.exists() and REFERENCE.exists(), 'build both importers with --with-blood')
class ImportTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        symbols = subprocess.check_output(['nm', '-g', IMPORT])
        if b'chupa_blood_halo_emit_bank' not in symbols:
            self.skipTest('chupa-import is the fallback build')

    def run_map(self, exe, data):
        path = self.root / 'input.map'
        path.write_bytes(data)
        with tempfile.TemporaryDirectory(dir=self.root) as out:
            result = subprocess.run([exe, out, path], timeout=5, capture_output=True)
            self.assertIn(result.returncode, (0, 1), result.stderr)
            level = Path(out) / 'test'
            if result.returncode:
                self.assertFalse((level / 'index').exists())
                return None
            return {p.name: p.read_bytes() for p in level.iterdir()}

    def test_exact_banks(self):
        tags = fixture()
        expected = self.run_map(REFERENCE, encode(tags))
        if expected is None:
            self.fail('C reference rejected the valid synthetic map')
        self.assertEqual(set(expected), {'index', *BANKS})
        patched = tags.copy()
        for at, offset in ((280, 2048), (328, 2051), (680, 2053), (2336, 2057)):
            put(patched, at, offset)
        self.assertEqual([expected[k] for k in BANKS], [b'ijkab', b'mno!', b'cdefgh', patched])
        self.assertEqual(expected['index'][92:], b''.join(hashlib.sha256(expected[k]).digest() for k in BANKS))
        for packed in (False, True, False):
            self.assertEqual(self.run_map(IMPORT, encode(tags, packed)), expected)

    def test_header_and_truncation(self):
        original = encode(fixture())
        invalid = [original[:n] for n in (0, 2047, 2048, len(original)-1)]
        for at, value in ((0, 0), (4, 6), (8, 0xffffffff), (16, 2047), (20, 35),
                          (20, 0xffffffff), (32, 0), (32, 47), (96, 3), (2044, 0)):
            data = original.copy()
            put(data, at, value)
            invalid.append(data)
        data = original.copy()
        data[32:64] = b'a' * 32
        invalid.append(data)
        for i, data in enumerate(invalid):
            with self.subTest(case=i):
                for exe in (IMPORT, REFERENCE):
                    self.assertIsNone(self.run_map(exe, data))

    def test_empty_directory(self):
        tags = fixture()[:36]
        put(tags, 12, 0)
        result = self.run_map(IMPORT, encode(tags))
        self.assertIsNotNone(result)
        self.assertEqual(result, self.run_map(REFERENCE, encode(tags)))

    def test_invalid_ranges(self):
        for at, value in ((0, 35), (12, 65536), (56, BASE-1), (244, BASE+2559),
                          (280, 2047), (284, 0xffffffff), (596, 65536), (600, BASE+2559),
                          (680, 2061), (2328, BASE+2550), (2340, 0xffffffff)):
            with self.subTest(at=at):
                tags = fixture()
                put(tags, at, value)
                for exe in (IMPORT, REFERENCE):
                    self.assertIsNone(self.run_map(exe, encode(tags)))

    def test_seeded_mutations(self):
        rng = random.Random(581)
        for _ in range(40):
            tags = fixture()
            at = rng.choice((12, 36, 56, 240, 244, 280, 284, 520, 524, 596, 600, 672, 680, 2324, 2336))
            tags[at + rng.randrange(4)] ^= 1 << rng.randrange(8)
            data = encode(tags)
            with self.subTest(at=at):
                self.assertEqual(self.run_map(IMPORT, data), self.run_map(REFERENCE, data))
