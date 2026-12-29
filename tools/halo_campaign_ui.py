"""Convert the original UI map's campaign level-select screen for Blood.

Writes transparent original-style screens to build/campaign/ui from a local
Xbox ui.map: the original sp_levels pictures, card frames, gradient, header,
and the map names/descriptions/fonts as they appear in the shipped UI.
Usage: .venv/bin/python tools/halo_campaign_ui.py [ui.map] [output]
"""
import argparse
import io
import json
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from halo_maps import Cache, visuals

ROOT = Path(__file__).resolve().parents[1]
SCREEN_W, SCREEN_H = 1280, 720
LAYOUT_W, LAYOUT_H = 640, 480
# The original 640x480 menu canvas is centred in the 852x480 frame and drawn
# at 1280x720 (the C shell's menu layout).
OFFSET_X = (852 - LAYOUT_W) / 2
SCALE = 1280 / 852


def box(x0, y0, x1, y1):
    return (round((x0 + OFFSET_X) * SCALE), round(y0 * SCALE),
            round((x1 + OFFSET_X) * SCALE), round(y1 * SCALE))


def png_from_bitmap(decoder, offset, frame=0):
    images = []
    decoder.bitmap(offset, lambda data: images.append(data) or 'image')
    if frame >= len(images):
        raise ValueError(f'bitmap has no frame {frame}')
    return Image.open(io.BytesIO(images[frame])).convert('RGBA')


def strings(cache, offset):
    return json.loads(cache.strings(offset, 'utf-16-le'))


def rect(data, offset):
    y0, x0, y1, x1 = struct.unpack_from('4h', data, offset)
    return box(y0, x0, y1, x1)


def extract(cache, output):
    tags = {name: p for kind, name, p in cache.tags if (kind, name)}
    decoder = visuals.Visuals(cache)
    gradient = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\gradient'])
    card0 = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\spinner_list_3_wide_item_background'], 0)
    card1 = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\spinner_list_3_wide_item_background'], 1)
    header = png_from_bitmap(decoder, tags[r'ui\shell\main_menu\solo_level_select\header_load_level'])
    previews = []
    pic = tags[r'ui\shell\bitmaps\sp_levels']
    for index in range(11):
        previews.append(png_from_bitmap(decoder, pic, index))
    names = strings(cache, tags[r'ui\shell\main_menu\map_list'])
    data = strings(cache, tags[r'ui\shell\main_menu\solo_level_select\map_data'])
    screen = tags[r'ui\shell\main_menu\solo_level_select\solo_level_select_screen']
    center = tags[r'ui\shell\main_menu\solo_level_select\replay_level_center_item']
    name_w = tags[r'ui\shell\main_menu\solo_level_select\replay_level_center_name']
    pic_w = tags[r'ui\shell\main_menu\solo_level_select\replay_level_center_pic']
    data_w = tags[r'ui\shell\main_menu\solo_level_select\replay_level_center_data']
    # Original widget coordinates (y0,x0,y1,x1) from ui.map's definitions.
    card_rects = [
        (72, 75, 237, 405),
        (239, 75, 402, 401),
        (406, 75, 568, 401),
    ]
    name_rects = [(83, 204, 227, 247), (250, 204, 395, 247), (417, 204, 563, 247)]
    pic_rects = [(85, 87, 201, 201), (252, 87, 392, 201), (417, 87, 563, 201)]
    data_rects = [(83, 258, 227, 394), (250, 258, 395, 394), (417, 258, 563, 394)]
    header_rect = (35, 11, 341, 70)
    font_path = ROOT / 'port/assets/fonts/CyborgInterfaceGothic-Regular.ttf'
    font_large = ImageFont.truetype(str(font_path), 24)
    font_small = ImageFont.truetype(str(font_path), 17)
    font_tiny = ImageFont.truetype(str(font_path), 14)
    output.mkdir(parents=True, exist_ok=True)

    for selected in range(10):
        canvas = Image.new('RGBA', (SCREEN_W, SCREEN_H), (0, 0, 0, 255))
        canvas.alpha_composite(gradient.resize((SCREEN_W, SCREEN_H), Image.Resampling.BILINEAR))
        hx0, hy0, hx1, hy1 = box(*header_rect)
        canvas.alpha_composite(header.resize((hx1 - hx0, hy1 - hy0), Image.Resampling.BILINEAR), (hx0, hy0))
        for slot, level in enumerate((selected - 1, selected, selected + 1)):
            if level < 0 or level >= 10:
                continue
            x0, y0, x1, y1 = box(*card_rects[slot])
            card = card1 if slot == 1 else card0
            canvas.alpha_composite(card.resize((x1 - x0, y1 - y0), Image.Resampling.BILINEAR), (x0, y0))
            # level preview bitmap occupies the widget's picture bounds
            px0, py0, px1, py1 = box(*pic_rects[slot])
            canvas.alpha_composite(previews[level].resize((px1 - px0, py1 - py0), Image.Resampling.BILINEAR), (px0, py0))
            draw = ImageDraw.Draw(canvas)
            nx0, ny0, nx1, ny1 = box(*name_rects[slot])
            color = (255, 255, 255, 255) if slot == 1 else (173, 219, 255, 255)
            for line_i, line in enumerate(names[level].split('\r\n')):
                bbox = draw.textbbox((0, 0), line, font=font_large)
                tw = bbox[2] - bbox[0]
                draw.text(((nx0 + nx1 - tw) // 2, ny0 + 9 + line_i * 26), line,
                          font=font_large, fill=color)
            dx0, dy0, dx1, dy1 = box(*data_rects[slot])
            for line_i, line in enumerate(data[level].split('\r\n')):
                draw.text((dx0 + 8, dy0 + 8 + line_i * 22), line,
                          font=font_small, fill=(190, 225, 255, 255))
        # footer prompt, matching the original button strip's position
        draw = ImageDraw.Draw(canvas)
        draw.text((270, 676), 'A  SELECT      B  BACK', font=font_tiny, fill=(110, 194, 255, 255))
        canvas.save(output / f'campaign_{selected}.png')


    # Original multiplayer map-select screen: same three-card layout with the
    # original mp_map_list names, map_data descriptions and mp_map_grafix frames.
    mp_names = strings(cache, tags[r'ui\shell\main_menu\mp_map_list'])
    mp_data = strings(cache, tags[r'ui\shell\main_menu\multiplayer_type_select\mp_map_select\map_data'])
    mp_header_name = r'ui\shell\main_menu\multiplayer_type_select\mp_map_select\header_select_map'
    mp_header = png_from_bitmap(decoder, tags[mp_header_name])
    mp_pic = tags[r'ui\shell\bitmaps\mp_map_grafix']
    mp_previews = [png_from_bitmap(decoder, mp_pic, i) for i in range(14)]
    for selected in range(13):
        canvas = Image.new('RGBA', (SCREEN_W, SCREEN_H), (0, 0, 0, 255))
        canvas.alpha_composite(gradient.resize((SCREEN_W, SCREEN_H), Image.Resampling.BILINEAR))
        hx0, hy0, hx1, hy1 = box(*header_rect)
        canvas.alpha_composite(mp_header.resize((hx1 - hx0, hy1 - hy0), Image.Resampling.BILINEAR), (hx0, hy0))
        for slot, level in enumerate((selected - 1, selected, selected + 1)):
            if level < 0 or level >= 13:
                continue
            x0, y0, x1, y1 = box(*card_rects[slot])
            card = card1 if slot == 1 else card0
            canvas.alpha_composite(card.resize((x1 - x0, y1 - y0), Image.Resampling.BILINEAR), (x0, y0))
            px0, py0, px1, py1 = box(*pic_rects[slot])
            canvas.alpha_composite(mp_previews[level].resize((px1 - px0, py1 - py0), Image.Resampling.BILINEAR), (px0, py0))
            draw = ImageDraw.Draw(canvas)
            nx0, ny0, nx1, ny1 = box(*name_rects[slot])
            color = (255, 255, 255, 255) if slot == 1 else (173, 219, 255, 255)
            for line_i, line in enumerate(mp_names[level].split('\r\n')):
                bbox = draw.textbbox((0, 0), line, font=font_large)
                tw = bbox[2] - bbox[0]
                draw.text(((nx0 + nx1 - tw) // 2, ny0 + 9 + line_i * 26), line,
                          font=font_large, fill=color)
            dx0, dy0, dx1, dy1 = box(*data_rects[slot])
            if level < len(mp_data):
                for line_i, line in enumerate(mp_data[level].split('\r\n')):
                    draw.text((dx0 + 8, dy0 + 8 + line_i * 22), line,
                              font=font_small, fill=(190, 225, 255, 255))
        draw = ImageDraw.Draw(canvas)
        draw.text((270, 676), 'A  SELECT      B  BACK', font=font_tiny, fill=(110, 194, 255, 255))
        canvas.save(output / f'mp_select_{selected}.png')
    # Original profile and settings screens assembled from ui.map's header,
    # panel, row and gradient bitmaps. Profiles shows the local player slot;
    # Settings shows the Chupathingy profile-edit rows (source settings.xml).
    profile_header = png_from_bitmap(decoder, tags[r'ui\shell\main_menu\player_profiles_select\header_select_profile'])
    settings_header = png_from_bitmap(decoder, tags[r'ui\shell\main_menu\settings_select\player_setup\player_profile_edit\header_edit_profile_settings'])
    row_top = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\list_item_bkd_top'], 0)
    row_off = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\list_item_bkd'], 0)
    row_on = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\list_item_bkd'], 1)
    field = png_from_bitmap(decoder, tags[r'ui\shell\bitmaps\list_field'])

    def panel(canvas, header, rows, focus, title, right_lines):
        canvas.alpha_composite(header.resize((460, 88), Image.Resampling.BILINEAR), (410, 22))
        rdraw = ImageDraw.Draw(canvas)
        for i, label in enumerate(rows):
            y = 117 + i * 49
            tile = row_top if i == 0 else (row_on if i == focus else row_off)
            canvas.alpha_composite(tile.resize((348, 48), Image.Resampling.BILINEAR), (235, y))
            rdraw.text((250, y + 10), label, font=font_large,
                       fill=(255, 255, 255, 255) if i == focus else (46, 139, 255, 255))
        canvas.alpha_composite(field.resize((480, 543), Image.Resampling.BILINEAR), (572, 117))
        rdraw.text((600, 142), title, font=font_large, fill=(46, 139, 255, 255))
        for i, line in enumerate(right_lines):
            rdraw.text((600, 190 + i * 27), line, font=font_small, fill=(205, 230, 255, 255))
        rdraw.text((270, 676), 'A  SELECT      B  BACK', font=font_tiny, fill=(110, 194, 255, 255))

    # Profiles screen: one local profile slot.
    for focus in range(2):
        canvas = Image.new('RGBA', (SCREEN_W, SCREEN_H), (0, 0, 0, 255))
        canvas.alpha_composite(gradient.resize((SCREEN_W, SCREEN_H), Image.Resampling.BILINEAR))
        panel(canvas, profile_header, ['Player 1', 'Create new profile'], focus,
              'Player 1', ['Halo', 'Current Level:  The Pillar of Autumn',
                           'Skill:  Normal', 'Controls:  Keyboard and mouse'])
        canvas.save(output / f'profiles_{focus}.png')

    settings_labels = ['CHANGE NAME', 'CHANGE COLOR', 'CONTROLS SETUP', 'VIDEO SETUP',
                       'AUDIO SETUP', 'NETWORK SETUP', 'ADVANCED SETUP', 'ABOUT',
                       'SAVE CHANGES']
    settings_help = ['Rename this profile.', "Change this profile's multiplayer color.",
                     'Change the keyboard, mouse and controller settings.',
                     'Adjust the video and interface settings.',
                     'Adjust the audio settings.', 'Adjust network settings.',
                     'Open setup options.', 'About this build.', 'Save profile changes.']
    for focus in range(len(settings_labels)):
        canvas = Image.new('RGBA', (SCREEN_W, SCREEN_H), (0, 0, 0, 255))
        canvas.alpha_composite(gradient.resize((SCREEN_W, SCREEN_H), Image.Resampling.BILINEAR))
        panel(canvas, settings_header, settings_labels, focus, 'Player 1',
              [settings_help[focus], 'Current Profile:  Player 1'])
        canvas.save(output / f'settings_{focus}.png')

    # A small header used by the launch menu's other screens
    header.save(output / 'campaign_header.png')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', type=Path,
                        default=ROOT / 'build/bg-demo/menu-ref/maps/ui.map')
    parser.add_argument('output', nargs='?', type=Path, default=ROOT / 'build/campaign/ui')
    args = parser.parse_args()
    cache = Cache(args.source.read_bytes())
    extract(cache, args.output)
    print(f'{args.output}: campaign, mp_select, profiles and settings screens')


if __name__ == '__main__':
    main()
