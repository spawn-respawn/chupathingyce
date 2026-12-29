"""Bake the converted HOME widgets as transparent 1280x720 Blood overlays.

From the repository root with Pillow installed: python3 tools/blood_main_menu.py
main_N.png focuses zero-based row N. Only the three local title assets are read.
"""
import argparse
import struct
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
# Labels in buttons.png by title.bin action ID, not necessarily row order.
LABELS = ('CAMPAIGN', 'MULTIPLAYER', 'PROFILES', 'SETTINGS', 'QUIT')


def layout(path):
    data = path.read_bytes()
    if len(data) != 8 + 10 * len(LABELS):
        raise ValueError(f'{path}: expected a logo and five title rows')
    logo = struct.unpack_from('<4H', data)
    rows = list(struct.iter_unpack('<5H', data[8:]))
    if sorted(row[4] for row in rows) != list(range(len(LABELS))):
        raise ValueError(f'{path}: invalid or duplicate title action')
    for x, y, w, h in (logo, *(row[:4] for row in rows)):
        if not w or not h or x + w > 640 or y + h > 480:
            raise ValueError(f'{path}: widget outside 640x480 layout')
    if any(w > 256 or h > 64 for _, _, w, h, _ in rows):
        raise ValueError(f'{path}: row exceeds button atlas cell')
    return logo, rows


def draw(canvas, sprite, rect):
    # preview/main.c widget_rect: (160 + 1.5*x, 1.5*y). Work at 2x to
    # keep the half-pixel row positions and heights until the final resolve.
    x, y, w, h = rect
    sprite = sprite.resize((3*w, 3*h), Image.Resampling.LANCZOS)
    canvas.alpha_composite(sprite, (320 + 3*x, 3*y))


def export(frontend, output):
    logo_rect, rows = layout(frontend / 'title.bin')
    with Image.open(frontend / 'logo.png') as logo, Image.open(frontend / 'buttons.png') as buttons:
        if logo.size != (1024, 256) or buttons.size != (2048, 256*len(rows)):
            raise ValueError('unexpected title texture dimensions')
        base = Image.new('RGBA', (2560, 1440))
        draw(base, logo.crop((0, 0, 640, 256)).convert('RGBA'), logo_rect)
        output.mkdir(parents=True, exist_ok=True)
        print('640x480 widget rectangles (x, y, width, height):')
        print('LOGO', logo_rect)
        for focus, row in enumerate(rows):
            canvas = base.copy()
            for i, (x, y, w, h, _) in enumerate(rows):
                # draw_row uses two 4x bitmap states, clipped to the widget.
                left, top = (1024 if i == focus else 0), 256*i
                sprite = buttons.crop((left, top, left + 4*w, top + 4*h))
                draw(canvas, sprite.convert('RGBA'), (x, y, w, h))
            path = output / f'main_{focus}.png'
            canvas.resize((1280, 720), Image.Resampling.BOX).save(path)
            print(path.name, LABELS[row[4]], row[:4], 'action', row[4])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--frontend', type=Path, default=ROOT / 'build/bg-demo/standalone/frontend')
    parser.add_argument('--output', type=Path, default=ROOT / 'build/campaign/ui')
    args = parser.parse_args()
    export(args.frontend, args.output)
