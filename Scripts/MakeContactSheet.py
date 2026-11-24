"""Builds a contact sheet from a FeelCapture: 56 consecutive frames, 8 across and 7 down,
from 15 frames before a chosen moment to 40 after it (1/60 s apart).

    python Scripts/MakeContactSheet.py Saved/FeelCaptures/<name> [--event hit] [--index 0]
                                       [--center 123] [--out sheet.jpg] [--no-crop]

The moment is the --index'th event of kind --event in events.csv (default: the first hit), or
the frame given with --center. Each cell shows its frame number relative to that moment; the
moment itself has a red border. By default the picture is cropped to where the two fighters
are during those frames, so they are large enough to read; the frame number and state the game
stamps on every frame stay in the full frames.
"""
import argparse
import csv
import os

from PIL import Image, ImageDraw, ImageFont

BEFORE, AFTER, COLUMNS = 15, 40, 8
CELL = (480, 270)


def read(path):
    with open(path, newline='', encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))


def crop_box(rows, size):
    """One box, the frame's own shape, around both fighters over all the frames shown."""
    xs, ys = [], []
    for r in rows:
        px, py = float(r['p_screen_x']), float(r['p_screen_y'])
        if 0 <= px <= 1:
            xs.append(px)
            ys += [py - 0.22, py + 0.22]
        head, feet = float(r['b_head_y']), float(r['b_feet_y'])
        if 0 <= head <= 1:
            ys += [head, feet]
    if not xs or not ys:
        return None
    # The boss's horizontal place is not logged; it stands near the middle of the screen.
    left, right = min(xs + [0.5]) - 0.16, max(xs + [0.5]) + 0.16
    top, bottom = min(ys) - 0.05, max(ys) + 0.05
    width = max(right - left, (bottom - top))  # fractions of a 16:9 frame: equal fractions keep the shape
    height = width
    cx, cy = (left + right) / 2, (top + bottom) / 2
    width, height = min(width, 1.0), min(height, 1.0)
    x0 = min(max(cx - width / 2, 0.0), 1.0 - width)
    y0 = min(max(cy - height / 2, 0.0), 1.0 - height)
    return int(x0 * size[0]), int(y0 * size[1]), int((x0 + width) * size[0]), int((y0 + height) * size[1])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('capture')
    parser.add_argument('--event', default='hit')
    parser.add_argument('--index', type=int, default=0)
    parser.add_argument('--center', type=int)
    parser.add_argument('--out')
    parser.add_argument('--no-crop', action='store_true')
    args = parser.parse_args()

    frames = read(os.path.join(args.capture, 'frames.csv'))
    events = read(os.path.join(args.capture, 'events.csv'))
    center = args.center
    label = 'frame %s' % center
    if center is None:
        matching = [e for e in events if e['kind'] == args.event]
        if len(matching) <= args.index:
            raise SystemExit('no event "%s" number %d in %s' % (args.event, args.index, args.capture))
        center = int(matching[args.index]['frame'])
        label = '%s %d: %s %s' % (args.event, args.index, matching[args.index]['who'], matching[args.index]['detail'])

    numbers = list(range(center - BEFORE, center + AFTER + 1))
    by_frame = {int(r['frame']): r for r in frames}
    shown = [by_frame[n] for n in numbers if n in by_frame]
    font = ImageFont.truetype('arial.ttf', 26)
    rows = (len(numbers) + COLUMNS - 1) // COLUMNS
    sheet = Image.new('RGB', (CELL[0] * COLUMNS, CELL[1] * rows + 40), (20, 20, 20))
    draw = ImageDraw.Draw(sheet)
    draw.text((10, 6), '%s | %s | frame 0 = capture frame %d | 1 frame = 1/60 s' % (os.path.basename(os.path.normpath(args.capture)), label, center), fill=(255, 255, 255), font=font)

    box = None
    for i, n in enumerate(numbers):
        path = os.path.join(args.capture, 'frame_%04d.png' % n)
        x, y = (i % COLUMNS) * CELL[0], (i // COLUMNS) * CELL[1] + 40
        if os.path.exists(path):
            image = Image.open(path).convert('RGB')
            if box is None and not args.no_crop:
                box = crop_box(shown, image.size) or (0, 0) + image.size
            if not args.no_crop:
                image = image.crop(box)
            sheet.paste(image.resize(CELL, Image.LANCZOS), (x, y))
        relative = n - center
        draw.rectangle((x, y, x + 74, y + 32), fill=(0, 0, 0))
        draw.text((x + 6, y + 2), '%+d' % relative, fill=(255, 220, 60), font=font)
        if relative == 0:
            draw.rectangle((x + 1, y + 1, x + CELL[0] - 2, y + CELL[1] - 2), outline=(255, 40, 40), width=5)

    out = args.out or os.path.join(args.capture, 'sheet_%s_%d.jpg' % (args.event if args.center is None else 'frame', args.index if args.center is None else center))
    sheet.save(out, quality=88)
    print(out)


if __name__ == '__main__':
    main()
