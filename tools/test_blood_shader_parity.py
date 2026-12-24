"""Differential check of Blood live-world shader output against the Python exporter."""
import hashlib
import json
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'build/engine/libchupa_shell_blood.a'
IMPORT = ROOT / 'build/chupa-import'
PROBE = ROOT / 'tools/tests/blood/world_live_pipeline.c'
LIBRARY = ROOT / 'build/all-maps-bc1-test'
SOURCE = LIBRARY / 'source/bloodgulch.map'
sys.path.insert(0, str(ROOT / 'tools'))
import test_blood_bsp_glb as media_fixture  # noqa: E402


def load_glb(path):
    data = Path(path).read_bytes()
    size = struct.unpack_from('<I', data, 12)[0]
    doc = json.loads(data[20:20 + size])
    return doc, data[20 + size + 8:]


def rounded(value, places=3):
    if isinstance(value, bool):
        return value
    if isinstance(value, (int, float)):
        value = float(value)
        return round(value if abs(value) >= 0.5 * 10 ** -places else 0.0, places)
    return value


class CanonicalGlb:
    def __init__(self, path):
        self.doc, self.binary = load_glb(path)
        doc, data = self.doc, self.binary
        self.images = []
        self.hashes = []
        for image in doc['images']:
            view = doc['bufferViews'][image['bufferView']]
            raw = data[view['byteOffset']:view['byteOffset'] + view['byteLength']]
            width, height, _, _, faces, levels, _ = struct.unpack_from('<7I', raw, 20)
            offset, length, _ = struct.unpack_from('<3Q', raw, 80)
            self.hashes.append(hashlib.sha256(raw).hexdigest())
            self.images.append((raw, width, height, faces, levels,
                                raw[offset:offset + length]))
        views = {v['name']: v for v in doc['bufferViews'] if v.get('name')}
        self.programs = []
        if 'CHUPA_programs_1' in views:
            view = views['CHUPA_programs_1']
            raw = data[view['byteOffset']:view['byteOffset'] + view['byteLength']]
            self.programs = [struct.unpack_from('<452f', raw, i)
                             for i in range(0, len(raw), 452 * 4)]
        self.views = views

    def image_key(self, index):
        _, width, height, faces, levels, _ = self.images[index]
        if faces == 1 and levels == 1:
            return ('derived', width, height)
        return self.hashes[index]

    def texture_key(self, index):
        return self.image_key(self.doc['textures'][index]['source'])

    def program_key(self, index):
        if not index:
            return None
        row = list(self.programs[index - 1])
        out = [rounded(x, 4) for x in row[:4]]
        if row[2] == 2:
            for slot in range(4):
                rec = row[4 + 24 * slot:4 + 24 * (slot + 1)]
                out.append(self.image_key(int(rec[0]) - 1) if rec[0] > 0 else 0)
                out.extend(rounded(x) for x in rec[1:4])
                out.extend([0.0] * 20)
        else:
            for slot in range(4):
                rec = row[4 + 24 * slot:4 + 24 * (slot + 1)]
                out.append(self.image_key(int(rec[0]) - 1) if rec[0] > 0 else 0)
                out.extend(rounded(x) for x in rec[1:24])
            for stage in range(8):
                out.extend(rounded(x) for x in row[100 + 44 * stage:100 + 44 * (stage + 1)])
        return tuple(out)

    def material_key(self, material):
        pbr = material.get('pbrMetallicRoughness', {})
        result = {
            'alphaMode': material.get('alphaMode', 'OPAQUE'),
            'alphaCutoff': rounded(material.get('alphaCutoff', 0.5), 4),
            'doubleSided': bool(material.get('doubleSided', False)),
            'metal': rounded(pbr.get('metallicFactor', 1), 4),
            'rough': rounded(pbr.get('roughnessFactor', 1), 4),
            'baseFactor': tuple(rounded(x, 4) for x in pbr.get('baseColorFactor', [1, 1, 1, 1])),
        }
        if 'baseColorTexture' in pbr:
            result['base'] = self.texture_key(pbr['baseColorTexture']['index'])
        for key in ('normalTexture', 'emissiveTexture'):
            if key in material:
                result[key] = self.texture_key(material[key]['index'])
        if 'emissiveTexture' in material:
            result['emissiveFactor'] = tuple(rounded(x, 4) for x in material.get('emissiveFactor', [1, 1, 1]))
        if 'occlusionTexture' in material:
            result['occlusion'] = self.texture_key(material['occlusionTexture']['index'])
            result['occ_uv'] = material['occlusionTexture'].get('texCoord', 0)
        extensions = {}
        for name, value in material.get('extensions', {}).items():
            if name == 'CHUPA_surface':
                surface = {}
                for field, values in value.items():
                    if field in ('reflection', 'glowMask'):
                        surface[field] = [self.image_key(int(values[0]))] + [rounded(x) for x in values[1:]]
                    elif field == 'program':
                        surface[field] = self.program_key(int(values[0]))
                    elif field == 'fog':
                        surface[field] = [rounded(x, 3) if i == 5 else rounded(x, 2)
                                          for i, x in enumerate(values)]
                    else:
                        surface[field] = [rounded(x) for x in values]
                extensions[name] = surface
            elif name == 'KHR_materials_specular':
                texture = value.get('specularTexture')
                extensions[name] = self.texture_key(texture['index']) if texture else None
            else:
                extensions[name] = True
        if extensions:
            result['extensions'] = extensions
        return json.dumps(result, sort_keys=True)


@unittest.skipUnless(sys.platform == 'darwin' and platform.machine() == 'arm64',
                     'Blood shell archive targets native macOS arm64')
@unittest.skipUnless(ARCHIVE.is_file(), 'configure --with-blood and build the shell archive first')
@unittest.skipUnless(SOURCE.is_file() and (LIBRARY / 'bloodgulch.map.json').is_file(),
                     'missing local Blood Gulch library/source')
class BloodShaderParityTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc')
        if not cc:
            raise unittest.SkipTest('requires a C compiler')
        if not IMPORT.is_file() or b'chupa_blood_halo_emit_bank' not in subprocess.check_output(
                ['nm', '-gU', str(IMPORT)]):
            raise unittest.SkipTest('build chupa-import with --with-blood')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        root = Path(cls.tmp.name)
        stub = root / 'stub.c'
        stub.write_text(media_fixture.STUB)
        cls.probe = root / 'live-pipeline'
        subprocess.run([cc, '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I.', '-Iengine', '-DCHUPA_BLOOD_GLB', str(PROBE),
                        'games/halo/assets/media/v5/blood_glb.c', str(stub), str(ARCHIVE),
                        '-lm', '-o', str(cls.probe)],
                       cwd=ROOT, check=True, timeout=120)

    def test_local_live_materials_and_programs_match_python(self):
        root = Path(self.tmp.name)
        converted = Path(tempfile.mkdtemp(dir=root)) / 'converted'
        converted.mkdir()
        subprocess.run([str(IMPORT), str(converted), str(SOURCE)],
                       cwd=ROOT, check=True, capture_output=True, timeout=60)
        level = converted / 'bloodgulch'
        index = (level / 'index').read_bytes()
        sizes = struct.unpack_from('<4I', index, 76)
        bank_start = 2048 + sizes[0] + sizes[1]
        blood_path = Path(tempfile.mkdtemp(dir=root)) / 'blood.glb'
        result = subprocess.run([str(self.probe), str(level / 'tags'), str(level / 'pixels'),
                                 str(level / 'structures'), str(bank_start), str(blood_path)],
                                capture_output=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stderr)
        python_dir = Path(tempfile.mkdtemp(dir=root)) / 'python'
        reference = subprocess.run([sys.executable, 'tools/halo_levels.py', str(LIBRARY),
                                    str(python_dir), '--names', 'bloodgulch', '--live', '--ktx2'],
                                   cwd=ROOT, capture_output=True, text=True, timeout=120)
        if reference.returncode != 0:
            self.skipTest('Python exporter unavailable: ' + reference.stderr[-200:])
        blood = CanonicalGlb(blood_path)
        expected = CanonicalGlb(python_dir / 'bloodgulch-00.glb')
        self.assertEqual(len(blood.images), len(expected.images))
        # Raw images are byte-identical. Only the ten derived baked BSP
        # textures differ slightly from Python's NumPy/Pillow pixel rounding.
        expected_hashes = set(expected.hashes)
        blood_hashes = set(blood.hashes)
        derived_blood = [(im[1], im[2], im[3], im[4], im[5])
                         for h, im in zip(blood.hashes, blood.images) if h not in expected_hashes]
        derived_python = [(im[1], im[2], im[3], im[4], im[5])
                          for h, im in zip(expected.hashes, expected.images) if h not in blood_hashes]
        self.assertEqual(len(blood_hashes & expected_hashes), 95)
        self.assertEqual(len(derived_blood), 10)
        self.assertEqual(len(derived_python), 10)
        self.assertTrue(all(im[2] == 1 and im[3] == 1 for im in derived_blood + derived_python))
        derived_blood = [(w, h, pixels) for w, h, _, _, pixels in derived_blood]
        derived_python = [(w, h, pixels) for w, h, _, _, pixels in derived_python]
        self.assertEqual(sorted((w, h) for w, h, _ in derived_blood),
                         sorted((w, h) for w, h, _ in derived_python))
        # Match derived pixels by dimensions and nearest mean absolute delta.
        remaining = list(derived_python)
        for width, height, pixels in derived_blood:
            candidates = [item for item in remaining if item[0] == width and item[1] == height]
            self.assertTrue(candidates)
            def mean_delta(item):
                other = item[2]
                return sum(abs(a - b) for a, b in zip(pixels, other)) / len(pixels)
            match = min(candidates, key=mean_delta)
            remaining.remove(match)
            deltas = [abs(a - b) for a, b in zip(pixels, match[2])]
            self.assertLessEqual(max(deltas), 24)
            self.assertLess(sum(deltas) / len(deltas), 1.5)
        self.assertEqual(len(blood.views), len(expected.views))
        for name in expected.views:
            if name != 'CHUPA_programs_1':
                self.assertEqual(blood.views[name]['byteLength'], expected.views[name]['byteLength'], name)
        self.assertGreater(blood.views['CHUPA_programs_1']['byteLength'], 0)
        self.assertEqual(
            set(blood.material_key(m) for m in blood.doc['materials']),
            set(expected.material_key(m) for m in expected.doc['materials']))


if __name__ == '__main__':
    unittest.main()
