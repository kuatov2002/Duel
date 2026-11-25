"""Lays out frames rendered by Scripts/Editor/RenderClipSheet.py as one contact sheet.

    python Scripts/MakeClipSheet.py <frames_dir> <out.jpg> [--title "..."] [--times 0,0.1,...] [--cols 8]

Each cell is labelled with its index and clip time; the title names the clip and what to look for.
"""
import argparse
import os

from PIL import Image, ImageDraw


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('frames')
    ap.add_argument('out')
    ap.add_argument('--title', default='')
    ap.add_argument('--times', default='')
    ap.add_argument('--cols', type=int, default=8)
    ap.add_argument('--cell', type=int, default=240)
    a = ap.parse_args()
    files = sorted(f for f in os.listdir(a.frames) if f.startswith('frame_'))
    times = a.times.split(',') if a.times else [''] * len(files)
    rows = (len(files) + a.cols - 1) // a.cols
    head = 28 if a.title else 0
    sheet = Image.new('RGB', (a.cols * a.cell, rows * a.cell + head), (20, 20, 20))
    draw = ImageDraw.Draw(sheet)
    if a.title:
        draw.text((8, 8), a.title, fill=(255, 255, 255))
    for i, f in enumerate(files):
        im = Image.open(os.path.join(a.frames, f)).convert('RGB').resize((a.cell, a.cell))
        x, y = (i % a.cols) * a.cell, head + (i // a.cols) * a.cell
        sheet.paste(im, (x, y))
        label = '%d' % i + ('  %ss' % times[i] if i < len(times) and times[i] else '')
        draw.rectangle([x, y, x + 90, y + 16], fill=(0, 0, 0))
        draw.text((x + 4, y + 2), label, fill=(255, 255, 0))
    sheet.save(a.out, quality=88)


if __name__ == '__main__':
    main()
