"""Build a tiny self-contained glTF fixture without a Blender dependency."""

import json
import os
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path
from unittest import SkipTest

ROOT = Path(__file__).resolve().parents[1]


def png_chunk(tag, payload):
    return struct.pack('>I', len(payload)) + tag + payload + struct.pack('>I', zlib.crc32(tag + payload))


def fixture(path, invalid=None):
    png = (b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', struct.pack('>IIBBBBB', 1, 1, 8, 2, 0, 0, 0))
           + png_chunk(b'IDAT', zlib.compress(bytes([0, 255, 128, 64]))) + png_chunk(b'IEND', b''))
    vertex = struct.Struct('<5f')
    vertices = b''.join(vertex.pack(x, y, 0, u, v) for x, y, u, v in
                        [(-1, -1, 0, 1), (1, -1, 1, 1), (1, 1, 1, 0), (-1, 1, 0, 0)])
    indices = struct.pack('<6H', 0, 1, 2, 0, 2, 7 if invalid == 'index' else 3)
    binary = vertices + indices + png
    doc = {
        'asset': {'version': '2.0'}, 'scene': 1, 'scenes': [{'nodes': [4]}, {'nodes': [0]}],
        'nodes': [{'children': [1, 2, 3], 'translation': [3, 2, -1], 'scale': [2, 1, 1]},
                  {'mesh': 0}, {'mesh': 0, 'translation': [-2.5, 0, 0]},
                  {'mesh': 0, 'translation': [2.5, 0, 0]}, {'mesh': 0, 'translation': [90, 0, 0]}],
        'meshes': [{'primitives': [{'attributes': {'POSITION': 0, 'TEXCOORD_0': 1},
                                    'indices': 2, 'material': 0}]}],
        'materials': [{'pbrMetallicRoughness': {'baseColorTexture': {'index': 0},
                                                'baseColorFactor': [0.5, 1, 1, 1]}}],
        'textures': [{'source': 0}], 'images': [{'bufferView': 2, 'mimeType': 'image/png'}],
        'accessors': [{'bufferView': 0, 'componentType': 5126, 'count': 4, 'type': 'VEC3',
                       'min': [-1, -1, 0], 'max': [1, 1, 0]},
                      {'bufferView': 0, 'byteOffset': 12, 'componentType': 5126, 'count': 4, 'type': 'VEC2'},
                      {'bufferView': 1, 'componentType': 5123, 'count': 6, 'type': 'SCALAR'}],
        'bufferViews': [{'buffer': 0, 'byteLength': 80, 'byteStride': 20},
                        {'buffer': 0, 'byteOffset': 80, 'byteLength': 12},
                        {'buffer': 0, 'byteOffset': 92, 'byteLength': len(png)}],
        'buffers': [{'byteLength': len(binary)}],
    }
    if invalid == 'external':
        doc['buffers'][0]['uri'] = 'external.bin'
    elif invalid == 'bounds':
        doc['accessors'][1]['count'] = 10000000
    elif invalid == 'image':
        doc['bufferViews'][2]['byteLength'] = 8
    elif invalid == 'cycle':
        doc['nodes'][1]['children'] = [0]
    elif invalid == 'alpha':
        doc['materials'][0]['alphaMode'] = 'BLEND'
    header = json.dumps(doc).encode()
    header += b' ' * (-len(header) % 4)
    binary += b'\0' * (-len(binary) % 4)
    chunks = (struct.pack('<I4s', len(header), b'JSON') + header
              + struct.pack('<I4s', len(binary), b'BIN\0') + binary)
    path.write_bytes(struct.pack('<4sII', b'glTF', 2, len(chunks) + 12) + chunks)


def test_glb(tmp_path):
    cc = shutil.which('clang')
    if not cc:
        raise SkipTest('clang required')
    test = tmp_path / 'glb-test'
    subprocess.run([cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-Iengine', '-Iport/third_party/stb',
                    'engine/platform/glb.c',
                    'tools/tests/glb_test.c', '-lm', '-o', str(test)], cwd=ROOT, check=True, timeout=60)
    path = tmp_path / 'scene.glb'
    fixture(path)
    subprocess.run([test, path], check=True, timeout=10)
    for bad in ('index', 'bounds', 'external', 'image', 'cycle', 'alpha'):
        fixture(path, bad)
        subprocess.run([test, path, 'reject'], check=True, timeout=10)
    path.write_bytes(b'glTF')
    subprocess.run([test, path, 'reject'], check=True, timeout=10)


def test_glb_gpu(tmp_path):
    if sys.platform != 'darwin' or os.environ.get('CHUPA_TEST_METAL') != '1':
        raise SkipTest('needs a macOS desktop and CHUPA_TEST_METAL=1')
    path = tmp_path / 'scene.glb'
    fixture(path)
    subprocess.run(['ninja', 'room_demo'], cwd=ROOT, check=True, timeout=60)
    result = subprocess.run([ROOT / 'build/room_demo/chupa-room', '--glb-smoke', path], cwd=tmp_path,
                            check=True, capture_output=True, text=True, timeout=30)
    assert '3 draws, 6 triangles' in result.stdout
    rgb = list(map(int, result.stdout.split('center RGB ')[1].split()))
    assert len(rgb) == 3 and all(abs(a - b) <= 2 for a, b in zip(rgb, [188, 128, 64], strict=True))


if __name__ == '__main__':
    fixture(Path(sys.argv[1]))
