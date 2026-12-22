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


def add_skin(doc, binary, invalid):
    """A child-first palette, non-joint parent, indexed mesh and two clips."""
    data = bytearray(binary)

    def accessor(kind, count, payload, component=5126, **options):
        data.extend(bytes(-len(data) % 4))
        doc['accessors'].append({'type': kind, 'count': count, 'componentType': component,
                                 'bufferView': len(doc['bufferViews']), **options})
        doc['bufferViews'].append({'buffer': 0, 'byteOffset': len(data), 'byteLength': len(payload)})
        data.extend(payload)
        return len(doc['accessors']) - 1

    doc['scene'] = 0
    doc['scenes'] = [{'nodes': [0, 1]}]
    doc['nodes'] = [{'children': [2], 'translation': [3, 0, 0]}, {'mesh': 0, 'skin': 0},
                    {'children': [3]}, {'translation': [1, 0, 0]}]
    attrs = doc['meshes'][0]['primitives'][0]['attributes']
    attrs['JOINTS_0'] = accessor('VEC4', 4, bytes([2 if invalid == 'joint' else 0, 1, 0, 0])*4, 5121)
    attrs['WEIGHTS_0'] = accessor('VEC4', 4, bytes([0 if invalid == 'zero' else 255, 0, 0, 0])*4,
                                  5121, normalized=True)
    if invalid == 'extra':
        attrs['JOINTS_1'] = attrs['JOINTS_0']
        attrs['WEIGHTS_1'] = attrs['WEIGHTS_0']
    matrices = b''.join(struct.pack('<16f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, 0, 1)
                        for x in (-1, 0))
    bind = accessor('MAT4', 2, matrices)
    doc['skins'] = [{'joints': [3, 2], 'inverseBindMatrices': bind}]
    times = accessor('SCALAR', 3, struct.pack('<3f', 0, 0 if invalid == 'times' else 1, 2), min=[0], max=[2])
    positions = accessor('VEC3', 3, struct.pack('<9f', 1, 0, 0, 4, 0, 0, 1, 0, 0))
    ends = accessor('SCALAR', 2, struct.pack('<2f', 0, 2), min=[0], max=[2])
    rotations = accessor('VEC4', 2, struct.pack('<8f', 0, 0, 0, 1, 0, 0, 0 if invalid == 'quaternion' else 1, 0))
    doc['animations'] = [
        {'samplers': [{'input': times, 'output': positions}],
         'channels': [{'sampler': 0, 'target': {'node': 3, 'path': 'translation'}}]},
        {'samplers': [{'input': times, 'output': positions, 'interpolation': 'STEP'},
                      {'input': ends, 'output': rotations}],
         'channels': [{'sampler': 0, 'target': {'node': 3, 'path': 'translation'}},
                      {'sampler': 1, 'target': {'node': 3, 'path': 'rotation'}}]},
    ]
    doc['buffers'][0]['byteLength'] = len(data)
    return bytes(data)


def world_fixture(doc, binary, mode):
    def stream(name, values):
        nonlocal binary
        binary += b'\0' * (-len(binary) % 4)
        doc['bufferViews'].append({'name': 'CHUPA_'+name+'_1', 'buffer': 0,
                                   'byteOffset': len(binary), 'byteLength': 4*len(values)})
        binary += struct.pack(f'<{len(values)}f', *values)

    if mode in ('combiner', 'detail', 'bad_program'):
        # A single stage: map0 * map0 + 0 * 0 -> scratch0.
        cmd = [0.] * 452
        cmd[:2] = [1,1]
        cmd[4:7] = [1,1,1]
        cmd[116:120] = [5,0,5,0]
        cmd[128] = 1
        doc['extensionsUsed'] = ['CHUPA_surface']
        if mode == 'detail':
            cmd[:3] = [4,0,2]
            cmd[28:31] = [1,2,2]
            doc['extensionsUsed'].append('CHUPA_display_space')
            doc['extensions'] = {'CHUPA_display_space': {}}
        stream('programs', cmd)
        value = 2 if mode == 'bad_program' else 1
        doc['materials'][0]['extensions'] = {'CHUPA_surface': {'program': [value]}}
    elif mode == 'point':
        stream('lights', [1,3,3, 5, 1,0,0,0])
    else:
        stream('planes', [1,0,0,0, -2, 9 if mode == 'bad_plane' else -1])
        stream('zones', [0,0,1,0,1,int(mode == 'zone'),0,0])
        if mode in ('volume','bad_volume'):
            stream('volumes', [0,0,1,10, 0,1,0,1,1,1] * (2 if mode == 'bad_volume' else 1))
        if mode == 'shadow':
            for sign in (1, -1):
                doc['nodes'][0]['children'].append(len(doc['nodes']))
                doc['nodes'].append({'mesh': 0, 'translation': [sign*.36,sign*1.48,-sign*.85]})
    doc['buffers'][0]['byteLength'] = len(binary)
    return binary


def fixture(path, invalid=None, animated=False):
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
    if invalid == 'mixed':
        # A non-indexed triangle followed by a second local copy of the indexed quad.
        doc['accessors'].append({**doc['accessors'][0], 'count': 3})
        primitives = doc['meshes'][0]['primitives']
        primitives.extend([{'attributes': {'POSITION': 3}}, primitives[0]])
    elif invalid == 'external':
        doc['buffers'][0]['uri'] = 'external.bin'
    elif invalid == 'bounds':
        doc['accessors'][1]['count'] = 10000000
    elif invalid == 'image':
        doc['bufferViews'][2]['byteLength'] = 8
    elif invalid == 'cycle':
        doc['nodes'][1]['children'] = [0]
    elif invalid in ('mask', 'blend', 'emission'):
        mat = doc['materials'][0]
        mat['pbrMetallicRoughness']['baseColorFactor'][3] = 0.25
        if invalid == 'emission':
            mat.update(emissiveFactor=[0.5, 0, 0], emissiveTexture={'index': 0})
        else:
            mat['alphaMode'] = invalid.upper()
    elif invalid in ('lightmap', 'incident', 'missing_uv1'):
        doc['extensionsUsed'] = ['CHUPA_lightmap']
        doc['materials'][0].update(alphaMode='BLEND', extensions={'CHUPA_lightmap': {}},
                                   occlusionTexture={'index': 0, 'texCoord': 1})
        if invalid != 'missing_uv1':
            doc['meshes'][0]['primitives'][0]['attributes']['TEXCOORD_1'] = 1
        if invalid == 'incident':
            # Fully directional light arriving from behind the tangent plane.
            binary += b'\0' * (-len(binary) % 4)
            doc['bufferViews'].append({'buffer': 0, 'byteOffset': len(binary), 'byteLength': 64})
            binary += struct.pack('<4f',0,0,-1,1)*4
            doc['accessors'].append({'bufferView': 3, 'componentType': 5126, 'count': 4, 'type': 'VEC4'})
            doc['meshes'][0]['primitives'][0]['attributes']['_CHUPA_INCIDENT'] = 3
            doc['buffers'][0]['byteLength'] = len(binary)
    elif invalid in ('fog', 'reflection', 'curve', 'layer', 'bad_fog', 'bad_layer', 'bad_motion', 'bad_glow'):
        doc['extensionsUsed'] = ['CHUPA_surface']
        fx = {'fog': [0, 1, 0, 0, 1, 1]}
        if invalid in ('reflection','curve'):
            # Constant normal and constant atlas make the expected contribution independent of UV.
            binary += b'\0' * (-len(binary) % 4)
            doc['bufferViews'].append({'buffer': 0, 'byteOffset': len(binary), 'byteLength': 48})
            binary += struct.pack('<3f', 0, 0, 1) * 4
            doc['accessors'].append({'bufferView': 3, 'componentType': 5126, 'count': 4, 'type': 'VEC3'})
            doc['meshes'][0]['primitives'][0]['attributes']['NORMAL'] = 3
            doc['buffers'][0]['byteLength'] = len(binary)
            fx = {'reflection': [0, 0.5, 0, 0, 0.5, 0, 0, 0]}
            if invalid == 'curve':
                fx['reflectionCurve'] = [.25,.25,1]
        elif invalid == 'bad_glow':
            fx = {'glowMask':[0,1,0,0]+[0]*12}
        elif invalid == 'layer':
            fx = {'motion': [0.1, -0.3, 1], 'layer1': [0, 2, 2, 0, 0, 0, 0]}
        elif invalid == 'bad_fog':
            fx = {'fog': [0, 0, 0, 5, 3, 1]}
        elif invalid == 'bad_layer':
            fx = {'layer1': [1, 2, 2, 0, 0, 0, 0]}
        elif invalid == 'bad_motion':
            fx = {'motion': [0, 1]}
        doc['materials'][0]['extensions'] = {'CHUPA_surface': fx}
    if invalid in ('combiner', 'detail', 'bad_program', 'point', 'sun', 'shadow', 'zone',
                   'bad_plane', 'volume', 'bad_volume'):
        binary = world_fixture(doc, binary, invalid)
    if animated:
        binary = add_skin(doc, binary, invalid)
    header = json.dumps(doc).encode()
    header += b' ' * (-len(header) % 4)
    binary += b'\0' * (-len(binary) % 4)
    chunks = (struct.pack('<I4s', len(header), b'JSON') + header
              + struct.pack('<I4s', len(binary), b'BIN\0') + binary)
    path.write_bytes(struct.pack('<4sII', b'glTF', 2, len(chunks) + 12) + chunks)


def compile_test(tmp_path, name):
    cc = shutil.which('clang')
    if not cc:
        raise SkipTest('clang required')
    test = tmp_path / name
    subprocess.run([cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-Iengine', '-Iport/third_party/stb',
                    'engine/platform/glb.c', 'engine/platform/glb_motion.c', 'engine/animation/pose.c',
                    'engine/animation/quaternion_blend.c', 'engine/assets/asset_source.c',
                    f'tools/tests/{name}.c', '-lm', '-o', str(test)], cwd=ROOT, check=True, timeout=60)
    return test


def test_motion(tmp_path):
    test = compile_test(tmp_path, 'glb_motion_test')
    path = tmp_path / 'animated.glb'
    fixture(path, animated=True)
    subprocess.run([test, path], check=True, timeout=10)
    for bad in ('joint', 'zero', 'extra', 'times', 'quaternion'):
        fixture(path, bad, animated=True)
        subprocess.run([test, path, 'reject'], check=True, timeout=10)


def test_glb(tmp_path):
    test = compile_test(tmp_path, 'glb_test')
    path = tmp_path / 'scene.glb'
    fixture(path)
    subprocess.run([test, path], check=True, timeout=10)
    fixture(path, 'mixed')
    subprocess.run([test, path, 'mixed'], check=True, timeout=10)
    fixture(path, 'lightmap')
    subprocess.run([test, path, 'lightmap'], check=True, timeout=10)
    for bad in ('index', 'bounds', 'external', 'image', 'cycle', 'missing_uv1',
                'bad_layer', 'bad_fog', 'bad_motion', 'bad_plane', 'bad_program', 'bad_volume', 'bad_glow'):
        fixture(path, bad)
        subprocess.run([test, path, 'reject'], check=True, timeout=10)
    path.write_bytes(b'glTF')
    subprocess.run([test, path, 'reject'], check=True, timeout=10)


def test_glb_gpu(tmp_path):
    metal = sys.platform == 'darwin' and os.environ.get('CHUPA_TEST_METAL') == '1'
    vulkan = sys.platform == 'linux' and os.environ.get('CHUPA_TEST_VULKAN') == '1'
    if not (metal or vulkan):
        raise SkipTest('needs CHUPA_TEST_METAL=1 or CHUPA_TEST_VULKAN=1 and a display')
    path = tmp_path / 'scene.glb'
    fixture(path)
    if not os.environ.get('CHUPA_GLB_VIEWER'):
        raise SkipTest('set CHUPA_GLB_VIEWER to a --glb-smoke executable')
    viewer = Path(os.environ['CHUPA_GLB_VIEWER']).resolve(strict=True)
    result = subprocess.run([viewer, '--glb-smoke', path], cwd=tmp_path,
                            check=True, capture_output=True, text=True, timeout=30)
    assert '3 draws, 6 triangles' in result.stdout
    rgb = list(map(int, result.stdout.split('center RGB ')[1].split()))
    assert len(rgb) == 3 and all(abs(a - b) <= 2 for a, b in zip(rgb, [188, 128, 64], strict=True))


    # The 1x1 lightmap multiplies the diffuse sample in linear space.
    samples = {}
    for mode in ('lightmap', 'incident', 'mask', 'blend', 'emission', 'fog', 'reflection', 'curve', 'layer',
                 'combiner', 'detail', 'point', 'sun', 'shadow', 'zone', 'volume'):
        fixture(path, mode)
        result = subprocess.run([viewer, '--glb-smoke', path], cwd=tmp_path,
                                check=True, capture_output=True, text=True, timeout=30)
        samples[mode] = list(map(int, result.stdout.split('center RGB ')[1].splitlines()[0].split()))
    assert all(abs(a-b) <= 2 for a,b in zip(samples['lightmap'], [188,61,9], strict=True))
    assert samples['mask'][0] < samples['blend'][0] < rgb[0]
    assert samples['emission'][0] >= 253
    assert samples['fog'] == [0, 255, 0]
    assert samples['reflection'][0] >= 253
    assert abs(samples['curve'][0]-225) <= 2  # sRGB encoding of 0.5 + 0.25 * white
    assert samples['layer'] == samples['lightmap']
    assert samples['combiner'] == samples['lightmap']
    assert samples['zone'] == [0,0,255]
    assert samples['volume'] == [0,255,0]
    assert samples['incident'] == [0,0,0]
    assert all(abs(a-b)<=1 for a,b in zip(samples['detail'],[128,64,16],strict=True))
    assert samples['point'][0] > rgb[0]
    assert samples['sun'][0] > samples['shadow'][0] >= rgb[0]-2

    fixture(path, animated=True)
    command = [viewer, '--glb-smoke', path, '--clip']
    for clip in (0, 1):
        result = subprocess.run([*command, str(clip)], cwd=tmp_path, check=True, capture_output=True,
                                text=True, timeout=30)
        frames = [line for line in result.stdout.splitlines() if line.startswith(f'GLB clip {clip} ')]
        assert len(frames) == 2
        first, middle = [list(map(int, line.split('center RGB ')[1].split())) for line in frames]
        assert first[0] > 170 and middle[0] < 100
    rejected = subprocess.run([*command, '2'], check=False, cwd=tmp_path, capture_output=True, text=True, timeout=10)
    assert rejected.returncode == 1 and 'clip index out of range' in rejected.stderr


if __name__ == '__main__':
    fixture(Path(sys.argv[1]))
