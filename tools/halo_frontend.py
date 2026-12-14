"""Cook the local Xbox UI and encounter sounds for Chupa. No cache needed at runtime."""
import argparse
import io
import math
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

if __package__:
    from .halo_maps import Cache, visuals
else:
    from halo_maps import Cache, visuals

ROOT = Path(__file__).resolve().parents[1] / 'port/assets'
UI = {
    'cursor': r'sound\sfx\ui\cursor', 'accept': r'sound\sfx\ui\forward', 'back': r'sound\sfx\ui\back',
    'error': r'sound\sfx\ui\flag_failure', 'intro': r'sound\music\title1\in', 'music': r'sound\music\title1\loops',
}
GAME = {
    'pickup': r'sound\sfx\weapons\weapon_pickup_ammo\ar_ammo', 'hit': r'sound\sfx\ui\shield_hit',
    'shot': r'sound\sfx\weapons\assault rifle\fire', 'empty': r'sound\sfx\weapons\assault rifle\dryfire',
}


def sound(cache, offset, all_tracks=False):
    """Flatten linked Xbox permutation fragments, not their interleaved disk order."""
    rate, = struct.unpack_from('<h', cache.data, offset+6)
    encoding, codec = struct.unpack_from('<hh', cache.data, offset+108)
    if rate not in (0, 1) or encoding not in (0, 1) or codec != 1:
        raise ValueError('expected mono/stereo Xbox ADPCM')
    channels = encoding+1
    pitch = cache.array(offset+152, 72)[0]
    tracks, = struct.unpack_from('<h', cache.data, pitch+44)
    records = cache.array(pitch+60, 124)
    if not 0 < tracks <= len(records):
        raise ValueError('invalid audio track count')
    chunks, seen = [], set()
    for track in range(tracks if all_tracks else 1):
        index = track
        while index != -1:
            if index in seen or not 0 <= index < len(records):
                raise ValueError('invalid permutation chain')
            seen.add(index)
            record = records[index]
            compression, index = struct.unpack_from('<hh', cache.data, record+40)
            size, _, start = struct.unpack_from('<III', cache.data, record+64)
            if compression != 1 or not size or size % (36*channels) or start+size > len(cache.data):
                raise ValueError('invalid audio block range')
            chunks.append(cache.data[start:start+size])
    return struct.pack('<4sII', b'XAD1', 22050 << rate, channels) + b''.join(chunks)


def backdrop(bitmap):
    sky = bitmap(r'sky\sky_x10\bitmaps\space').resize((1600, 900), Image.Resampling.BICUBIC).convert('RGB')
    stars = np.tile(np.asarray(bitmap(r'sky\space\bitmaps\stars').convert('RGB')), (4, 7, 1))[:900, :1600]
    sky = Image.fromarray(np.maximum(np.asarray(sky), stars))
    planet = bitmap(r'sky\planets\threshold space').resize((810, 810), Image.Resampling.LANCZOS)
    sky.paste(planet, (965, -245), planet)
    # Project the supplied ring textures onto a tilted, foreshortened ellipse.
    y, x = np.mgrid[0:900, 0:1600]
    for half, name in enumerate(('outer', 'inner')):
        texture = np.asarray(bitmap(f'scenery\\halo\\bitmaps\\halo {name} ring').convert('RGB'))
        u, v = (x-735)*.94-(y-503)*.342, (x-735)*.342+(y-503)*.94
        arc = np.sqrt(np.maximum(0, 1-(u/836)**2))
        edge = (-1 if half == 0 else 1)*arc*280
        t = (v-edge)/(48+half*54)
        mask = (t >= 0) & (t < 1) & (np.abs(u) < 836)
        pixels = np.array(sky)
        col = ((np.arcsin(u[mask]/836)/math.pi+.5)*(texture.shape[1]-1)).astype(int)
        row = (t[mask]*texture.shape[0]).astype(int)
        pixels[mask] = texture[row, col]
        sky = Image.fromarray(pixels)
    shade = 1-.84*np.exp(-((x-800)/505)**2)-.14*(y/900)
    return Image.fromarray((np.asarray(sky)*shade[..., None]).astype('uint8'))


def artwork(cache, output):
    decoder = visuals.Visuals(cache)
    textures = {n: p for k, n, p in cache.tags if k == 'bitm'}

    def bitmap(name):
        images = []
        decoder.bitmap(textures[name], lambda data: images.append(data) or 'image')
        return Image.open(io.BytesIO(images[0])).convert('RGBA')

    backdrop(bitmap).save(output / 'space.png')
    bitmap(r'ui\shell\main_menu\halo_logo').save(output / 'logo.png')
    menus = ROOT / 'menus/ce'
    # Fixed row order matches the native handlers and ce/main_menu.xml.
    buttons = ('load_campaign', 'multiplayer', 'profile', 'settings', 'quit')
    atlas = Image.new('RGBA', (1024, len(buttons)*128))
    for row, button in enumerate(buttons):
        name = f'main_menu/menu_{button}'
        for state in (0, 1):
            image = Image.open(menus / f'shell/{name}__{state}.png').convert('RGBA')
            atlas.paste(image.resize((512, 128), Image.Resampling.LANCZOS), (512*state, 128*row))
    atlas.save(output / 'buttons.png')
    font = ImageFont.truetype(ROOT / 'fonts/CyborgInterfaceGothic-Regular.ttf', 40)
    atlas = Image.new('RGBA', (16*56, 6*64))
    draw = ImageDraw.Draw(atlas)
    advances = []
    for i in range(96):
        draw.text((i%16*56+3, i//16*64+45), chr(i+32), font=font, anchor='ls', fill='white')
        advances.append(round(font.getlength(chr(i+32))))
    atlas.save(output / 'text.png')
    (output / 'widths.bin').write_bytes(bytes(advances))


def export(ui, game, output):
    output.mkdir(parents=True)
    for path, names in ((ui, UI), (game, GAME)):
        cache = Cache(path.read_bytes())
        tags = {name: offset for kind, name, offset in cache.tags if kind == 'snd!'}
        for key, name in names.items():
            (output / f'{key}.xad').write_bytes(sound(cache, tags[name], key == 'music'))
        if path == ui:
            artwork(cache, output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ui', type=Path)
    parser.add_argument('game', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    export(args.ui, args.game, args.output)
