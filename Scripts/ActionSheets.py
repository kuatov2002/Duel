"""Cuts a FeelCapture into one sheet per action and per contact kind (the task, section 3: every action
checked on a sheet of at least 12 frames).

    python Scripts/ActionSheets.py Saved/FeelCaptures/<name> Docs/ActionSheets

For every action that starts in the capture (player and boss, the first time each), 16 frames from its
start, every `step` frames (3 for the player's actions, 6 for the boss's series, which are longer). For
every kind of contact (Perfect, Late, Guard, Hit, posture break, deathblow), 16 consecutive frames from 6
before it. Each cell is labelled with the capture frame and the time from the event.
"""
import csv
import os
import sys

from PIL import Image, ImageDraw

capture, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
events = list(csv.DictReader(open(os.path.join(capture, 'events.csv'), encoding='utf-8-sig')))
frames = {int(r['frame']): r for r in csv.DictReader(open(os.path.join(capture, 'frames.csv'), encoding='utf-8-sig'))}
last = max(frames)


def sheet(name, start, step, title):
    cells = []
    for k in range(16):
        f = start + k * step
        path = os.path.join(capture, 'frame_%04d.png' % f)
        if f > last or not os.path.exists(path):
            break
        cells.append((f, path))
    if len(cells) < 12:
        return False
    w, h = Image.open(cells[0][1]).size
    cw, ch = 320, int(320 * h / w)
    img = Image.new('RGB', (cw * 8, ch * 2 + 24), (20, 20, 20))
    draw = ImageDraw.Draw(img)
    draw.text((6, 6), title, fill=(255, 255, 255))
    for i, (f, path) in enumerate(cells):
        x, y = (i % 8) * cw, 24 + (i // 8) * ch
        img.paste(Image.open(path).convert('RGB').resize((cw, ch)), (x, y))
        draw.rectangle([x, y, x + 92, y + 14], fill=(0, 0, 0))
        draw.text((x + 3, y + 1), '%d  %+.2fs' % (f, (f - start) / 60.0), fill=(255, 220, 0))
    img.save(os.path.join(out, name + '.jpg'), quality=82)
    return True


done = set()
made = []
for e in events:
    frame = int(e['frame'])
    if e['kind'] == 'action':
        key = (e['who'], e['detail'])
        if key in done:
            continue
        step = 6 if e['who'] == 'boss' and 'Boss' in e['detail'] and not any(x in e['detail'] for x in ('Flinch', 'Repelled')) else 3
        if sheet('%s_%s' % (e['who'], e['detail'].replace('DA_', '')), frame, step, '%s %s from its start, every %d frames (1/60 s)' % (e['who'], e['detail'], step)):
            done.add(key)
            made.append(key)
    elif e['kind'] == 'spark':
        grade = e['detail'].split()[0]
        key = ('contact', grade)
        if key in done:
            continue
        if sheet('contact_%s' % grade, max(0, frame - 6), 1, 'contact %s, 16 frames from 6 before (frame %d)' % (grade, frame)):
            done.add(key)
            made.append(key)
deathblows = [int(e['frame']) for e in events if e['kind'] == 'spark' and e['detail'].startswith('Deathblow')]
for name, frame in zip(('boss_LifeLost', 'boss_Death'), deathblows):
    if sheet(name, frame, 8, '%s: from the deathblow (frame %d), every 8 frames' % (name, frame)):
        made.append(('boss', name))
hp = [(f, float(frames[f]['p_hp'])) for f in sorted(frames)]
dead = next((f for (f0, a), (f, b) in zip(hp, hp[1:]) if a > 0 >= b), None)
if dead is not None and sheet('player_Death', max(0, dead - 6), 8, 'player death: health 0 at frame %d, every 8 frames from 6 before' % dead):
    made.append(('player', 'Death'))
print('%d sheets: %s' % (len(made), ', '.join('%s/%s' % k for k in made)))
