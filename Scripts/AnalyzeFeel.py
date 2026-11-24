"""Turns a FeelCapture into the numbers of Docs/FEEL_REPORT.md.

    python Scripts/AnalyzeFeel.py Saved/FeelCaptures/<name> [more captures...]

Everything is measured from frames.csv and events.csv, one row per 1/60 s frame. Each proxy is
printed only when the capture contains what it needs (a run, an attack, a hit...).
"""
import csv
import math
import os
import sys

DT = 1.0 / 60.0


def read(path):
    with open(path, newline='', encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))


def f(row, key):
    return float(row[key])


def dist2(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def foot_slide(frames):
    """Do the feet pedal as fast as the body travels? For every direction the player moves in
    (relative to the body), the planted foot's drift along the heading as a share of the body's
    travel: 0% is a foot nailed to the floor, +10% a foot dragged forward (pedalling 10% too
    slowly), -10% a foot slipping back. A foot is planted while it is within 2 cm of the lowest
    it gets during the stride around that frame (0.4 s either side). Locomotion only: an action
    moves the body by root motion."""
    span = 24
    top = max(f(r, 'p_speed') for r in frames)
    heights = {foot: [f(r, 'p_foot%s_z' % foot) for r in frames] for foot in 'lr'}
    lows = {foot: [min(heights[foot][max(0, i - span):i + span + 1]) for i in range(len(frames))] for foot in 'lr'}
    samples = {}
    for i in range(len(frames) - 1):
        a, b = frames[i], frames[i + 1]
        if a['p_action'] != '-' or f(a, 'p_speed') < 20:
            continue
        dx, dy = f(b, 'p_x') - f(a, 'p_x'), f(b, 'p_y') - f(a, 'p_y')
        body = math.hypot(dx, dy)
        if body < 0.5:
            continue
        ux, uy = dx / body, dy / body
        yaw = math.radians(f(a, 'p_yaw'))
        ahead, right = ux * math.cos(yaw) + uy * math.sin(yaw), -ux * math.sin(yaw) + uy * math.cos(yaw)
        heading = 'forward' if ahead > 0.7 else 'back' if ahead < -0.7 else 'right' if right > 0 else 'left'
        steady = f(a, 'p_speed') > 0.95 * top and f(b, 'p_speed') > 0.95 * top
        for foot in 'lr':
            if heights[foot][i] < lows[foot][i] + 2.0 and heights[foot][i + 1] < lows[foot][i] + 2.0:
                drift = (f(b, 'p_foot%s_x' % foot) - f(a, 'p_foot%s_x' % foot)) * ux + (f(b, 'p_foot%s_y' % foot) - f(a, 'p_foot%s_y' % foot)) * uy
                samples.setdefault((heading, 'steady' if steady else 'starting or stopping'), []).append(drift / body)
    lines = []
    for (heading, phase), ratios in sorted(samples.items()):
        if len(ratios) >= 6:
            # The ankle is still low while the foot touches down and lifts off, and it moves then.
            # The half of the low frames in which it moves least is the stance itself.
            core = sorted(ratios, key=abs)[:max(3, len(ratios) // 2)]
            lines.append('foot slide, %s, %s: %+.0f%% of the travel in stance (%d of %d low frames)' % (heading, phase, 100.0 * sum(core) / len(core), len(core), len(ratios)))
    return lines


def start_stop(frames):
    """Seconds from standing to 95% of top speed and back, for the first run in the capture."""
    speeds = [f(r, 'p_speed') if r['p_action'] == '-' else 0.0 for r in frames]
    top = max(speeds)
    if top < 100:
        return None
    begin = next(i for i, s in enumerate(speeds) if s > 5)
    full = next(i for i, s in enumerate(speeds) if s >= 0.95 * top)
    leave = next((i for i in range(full, len(speeds)) if speeds[i] < 0.95 * top), None)
    still = next((i for i in range(leave or full, len(speeds)) if speeds[i] < 5), None)
    return top, (full - begin + 1) * DT, ((still - leave + 1) * DT if leave is not None and still is not None else None)


def attack_travel(frames, events):
    """Centimetres the body travels during each attack of the player, from its start to its end."""
    out = []
    by_frame = {int(r['frame']): r for r in frames}
    for e in events:
        if e['kind'] != 'action' or e['who'] != 'player' or 'Attack' not in e['detail']:
            continue
        start = int(e['frame'])
        name = e['detail'].replace('DA_', '')
        end = start
        while end + 1 in by_frame and by_frame[end + 1]['p_action'] == name:
            end += 1
        if start in by_frame and end > start:
            a, b = by_frame[start], by_frame[end]
            out.append((name, (end - start) * DT, dist2((f(a, 'p_x'), f(a, 'p_y')), (f(b, 'p_x'), f(b, 'p_y'))),
                        dist2((f(b, 'p_x'), f(b, 'p_y')), (f(b, 'b_x'), f(b, 'b_y')))))
    return out


def framing(frames):
    rows = [r for r in frames if f(r, 'b_head_y') >= 0]
    if not rows:
        return None
    both = 100.0 * sum(int(r['both_on_screen']) for r in frames) / len(frames)
    height = [100.0 * (f(r, 'b_feet_y') - f(r, 'b_head_y')) for r in rows]
    separation = [dist2((f(r, 'p_x'), f(r, 'p_y')), (f(r, 'b_x'), f(r, 'b_y'))) for r in rows]
    near3m = [h for h, s in zip(height, separation) if 250 <= s <= 350]
    return both, sum(height) / len(height), (sum(near3m) / len(near3m) if near3m else None), sum(f(r, 'p_screen_x') for r in rows) / len(rows), sum(f(r, 'p_screen_y') for r in rows) / len(rows), sum(f(r, 'b_head_y') for r in rows) / len(rows)


def hitstops(frames, events):
    """For each hit: frames each fighter stays frozen, counted from the frame of the hit."""
    out = []
    by_frame = {int(r['frame']): r for r in frames}
    for e in events:
        if e['kind'] != 'hit':
            continue
        n = int(e['frame'])
        counts = []
        for who in 'pb':
            k = n
            while k in by_frame and int(by_frame[k][who + '_hitstop']):
                k += 1
            counts.append(k - n)
        out.append((n, e['who'], e['detail'].split(' ')[0], counts[0], counts[1]))
    return out


def analyze(capture):
    frames = read(os.path.join(capture, 'frames.csv'))
    events = read(os.path.join(capture, 'events.csv'))
    print('== %s: %d frames, %d events' % (os.path.basename(os.path.normpath(capture)), len(frames), len(events)))
    run = start_stop(frames)
    if run:
        print('  run: top speed %.0f cm/s, to 95%% of it in %.2f s, stop in %s' % (run[0], run[1], '%.2f s' % run[2] if run[2] is not None else 'not seen'))
        for line in foot_slide(frames):
            print('  ' + line)
    for name, seconds, travel, gap in attack_travel(frames, events):
        print('  %s: %.2f s, body travels %.0f cm, ends %.0f cm from the opponent (centre to centre)' % (name, seconds, travel, gap))
    shot = framing(frames)
    if shot:
        print('  framing: both whole on screen in %.0f%% of frames; boss height %.0f%% of the screen%s; player at x %.2f y %.2f, boss head at y %.2f (0 = left/top, 1 = right/bottom)' % (
            shot[0], shot[1], ' (%.0f%% at 2.5-3.5 m)' % shot[2] if shot[2] is not None else '', shot[3], shot[4], shot[5]))
    for n, who, outcome, p, b in hitstops(frames, events):
        print('  hit at frame %d on %s, %s: player frozen %d frames, boss %d frames (%.0f / %.0f ms)' % (n, who, outcome, p, b, p * DT * 1000, b * DT * 1000))
    presses = [e for e in events if e['kind'] == 'guard_press']
    if presses:
        print('  guard presses at frames %s' % ', '.join(e['frame'] for e in presses))


if __name__ == '__main__':
    for path in sys.argv[1:]:
        analyze(path)
