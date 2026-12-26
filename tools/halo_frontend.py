"""Cook the local Xbox UI and encounter sounds for Chupa. No cache needed at runtime."""
import argparse
import io
import struct
from pathlib import Path

from defusedxml import ElementTree as ET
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


def menu_art(output):
    """Compile desktop root child order, clip rectangles, actions and bitmap states."""
    menus = ROOT / 'menus'
    doc = ET.parse(menus / 'chupathingy/main_menu.xml')
    widgets = {w.attrib['name']: w for w in doc.findall('widget')}
    bitmaps = {b.attrib['name']: b for b in ET.parse(menus / 'ce/bitmaps.xml').findall('bitmap')}
    root = widgets['chupathingy/main_menu']
    children = {c.attrib['widget']: c for c in root.findall('child') if 'desktop' in c.get('platform', 'desktop')}
    targets = (r'ui\shell\main_menu\load_campaign_player_profile',
               r'ui\shell\main_menu\multiplayer_type_select\multiplayer_type_select_screen',
               'chupathingy/profiles/screen', 'chupathingy/settings/profile_edit_screen', 'chupathingy/quit_screen')

    def rect(child):
        widget = widgets[child.attrib['widget']]
        return (int(child.get('x', 0))+int(widget.get('left', 0)),
                int(child.get('y', 0))+int(widget.get('top', 0)),
                int(widget.attrib['width']), int(widget.attrib['height']))

    logo = children['chupathingy/main_menu_logo']
    layout = struct.pack('<4H', *rect(logo))
    column = children['chupathingy/main_menu_list']
    x, y, _, _ = rect(column)
    rows = widgets[column.attrib['widget']].findall('child')
    if len(rows) != len(targets):
        raise ValueError('unexpected desktop title row count')
    atlas = Image.new('RGBA', (2048, len(rows)*256))
    for row, child in enumerate(rows):
        item = widgets[child.attrib['widget']]
        accept = item.find("on[@event='a']")
        if accept is None:
            raise ValueError('missing accept action')
        left, top, width, height = rect(child)
        layout += struct.pack('<5H', x+left, y+top, width, height, targets.index(accept.attrib['open']))
        frames = bitmaps[item.attrib['bitmap']].findall('frame')
        if len(frames) != 2:
            raise ValueError('expected unfocused and focused frames')
        for state, frame in enumerate(frames):
            image = Image.open(menus / frame.attrib['png']).convert('RGBA')
            if image.size != (1024, 256) or (frame.get('width'), frame.get('height')) != ('256', '64'):
                raise ValueError('unexpected title bitmap scale')
            atlas.paste(image, (1024*state, 256*row))
    (output / 'title.bin').write_bytes(layout)
    atlas.save(output / 'buttons.png')


def quit_art(bitmap, output):
    """Bake the port's XML confirmation layer, retaining the prompt hit areas."""
    menus = ROOT / 'menus'
    doc = ET.parse(menus / 'chupathingy/quit.xml')
    widgets = {w.attrib['name']: w for w in doc.findall('widget')}
    screen = widgets['chupathingy/quit_screen']
    box = widgets['chupathingy/quit_text_box']
    children = {c.attrib['widget']: c for c in screen.findall('child')}
    strings = {s.attrib['name']: [v.attrib['text'] for v in s.findall('string')]
               for path in ('ce/strings.xml', 'chupathingy/quit.xml')
               for s in ET.parse(menus / path).findall('strings')}
    header = ET.parse(menus / 'ce/error.xml').find("widget[@name='error/header_are_you_sure']")
    if header is None:
        raise ValueError('missing quit header')
    layer = Image.new('RGBA', (2560, 1440))
    font_file = ROOT / 'fonts/CyborgInterfaceGothic-Regular.ttf'
    large = ImageFont.truetype(font_file, 56)
    small = ImageFont.truetype(font_file, 41)

    def position(child):
        return 320+3*int(child.get('x', 0)), 3*int(child.get('y', 0))

    x, y = position(children[box.attrib['name']])
    w, h = int(box.attrib['width']), int(box.attrib['height'])
    frame = bitmap(box.attrib['bitmap']).crop((0, 0, w, h))
    layer.alpha_composite(frame.resize((3*w, 3*h)), (x, y))
    draw = ImageDraw.Draw(layer)
    for widget in (box, header):
        x, y = position(children[widget.attrib['name']])
        x += 3*int(widget.get('text_x', 0))+11
        y += 3*int(widget.get('text_y', 0))+9
        lines = strings[widget.attrib['string_list']][int(widget.get('string_index', 0))]
        for line in lines.split(r'\n'):
            draw.text((x, y), line, font=large, fill='#'+widget.attrib['color'][3:])
            y += 63
    prompts = widgets['chupathingy/dialog_prompts'].findall('child')
    captions = strings['strings/common_button_captions']
    hits = []
    for index, prompt in enumerate(prompts[1::2]):
        x, y = position(prompt)
        label = '='+captions[2-index]
        draw.text((x, y+6), label, font=small, fill='#2896FF')
        hits.extend([position(prompts[2*index])[0]//2, y//2, round(small.getlength(label)/2)+56, 34])
    shade = bitmap(screen.attrib['bitmap']).getpixel((0, 0))
    (output / 'quit.bin').write_bytes(struct.pack('<4B8H', *shade, *hits))
    layer.save(output / 'quit.png')


def artwork(cache, output):
    decoder = visuals.Visuals(cache)
    textures = {n: p for k, n, p in cache.tags if k == 'bitm'}

    def bitmap(name):
        images = []
        decoder.bitmap(textures[name], lambda data: images.append(data) or 'image')
        return Image.open(io.BytesIO(images[0])).convert('RGBA')

    menu_art(output)
    quit_art(bitmap, output)
    bitmap(r'ui\shell\main_menu\halo_logo').save(output / 'logo.png')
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
