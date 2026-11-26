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


def foot_slide(frames, who='p'):
    """Do the feet pedal as fast as the body travels? For every direction the player moves in
    (relative to the body), the planted foot's drift along the heading as a share of the body's
    travel: 0% is a foot nailed to the floor, +10% a foot dragged forward (pedalling 10% too
    slowly), -10% a foot slipping back. A foot is planted while it is within 2 cm of the lowest
    it gets during the stride around that frame (0.4 s either side). Locomotion only: an action
    moves the body by root motion."""
    span = 24
    top = max(f(r, who + '_speed') for r in frames)
    heights = {foot: [f(r, who + '_foot%s_z' % foot) for r in frames] for foot in 'lr'}
    lows = {foot: [min(heights[foot][max(0, i - span):i + span + 1]) for i in range(len(frames))] for foot in 'lr'}
    samples = {}
    for i in range(len(frames) - 1):
        a, b = frames[i], frames[i + 1]
        if a[who + '_action'] != '-' or f(a, who + '_speed') < 20:
            continue
        dx, dy = f(b, who + '_x') - f(a, who + '_x'), f(b, who + '_y') - f(a, who + '_y')
        body = math.hypot(dx, dy)
        if body < 0.5:
            continue
        ux, uy = dx / body, dy / body
        yaw = math.radians(f(a, who + '_yaw'))
        ahead, right = ux * math.cos(yaw) + uy * math.sin(yaw), -ux * math.sin(yaw) + uy * math.cos(yaw)
        heading = 'forward' if ahead > 0.7 else 'back' if ahead < -0.7 else 'right' if right > 0 else 'left'
        steady = f(a, who + '_speed') > 0.95 * top and f(b, who + '_speed') > 0.95 * top
        for foot in 'lr':
            if heights[foot][i] < lows[foot][i] + 2.0 and heights[foot][i + 1] < lows[foot][i] + 2.0:
                drift = (f(b, who + '_foot%s_x' % foot) - f(a, who + '_foot%s_x' % foot)) * ux + (f(b, who + '_foot%s_y' % foot) - f(a, who + '_foot%s_y' % foot)) * uy
                samples.setdefault((heading, 'steady' if steady else 'starting or stopping'), []).append(drift / body)
    lines = []
    for (heading, phase), ratios in sorted(samples.items()):
        if len(ratios) >= 6:
            # The ankle is still low while the foot touches down and lifts off, and it moves then.
            # The half of the low frames in which it moves least is the stance itself.
            core = sorted(ratios, key=abs)[:max(3, len(ratios) // 2)]
            lines.append(('boss ' if who == 'b' else '') + 'foot slide, %s, %s: %+.0f%% of the travel in stance (%d of %d low frames)' % (heading, phase, 100.0 * sum(core) / len(core), len(core), len(ratios)))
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


def contacts(frames, events):
    """For every blow: how far apart the drawn blades are while both fighters are frozen, how
    long each is frozen, and how far the procedural layer then throws the attacker's sword tip."""
    out = []
    sparks = {int(e['frame']): e['detail'] for e in events if e['kind'] == 'spark'}
    for e in events:
        if e['kind'] != 'hit':
            continue
        at = int(e['frame'])
        grade = e['detail'].split(' ')[0]
        attacker = 'b' if e['who'] == 'player' else 'p'
        rows = frames[at - 1:at + 40]
        stop_p = sum(1 for r in rows[:15] if r['p_hitstop'] == '1')
        stop_b = sum(1 for r in rows[:15] if r['b_hitstop'] == '1')
        stopped = max(stop_p, stop_b)
        line = '%s on %s at frame %d: hitstop player %d, boss %d frames' % (grade, e['who'], at, stop_p, stop_b)
        if grade != 'Hit':
            gaps = [f(r, 'blade_gap') for r in rows[:max(stopped, 1)]]
            line += '; blades %.1f cm apart on the contact frame, %.1f at most while frozen' % (gaps[0], max(gaps))
        line += '; sparks %s' % ('on the same frame' if at in sparks else 'NOT on the contact frame')
        # The procedural recoil was removed (DECISIONS, D47); older captures still carry its column.
        after = [f(r, attacker + '_react') for r in rows[stopped:stopped + 25]] if attacker + '_react' in rows[0] else []
        if after and max(after) > 0.5:
            peak = max(range(len(after)), key=lambda i: after[i])
            line += '; attacker tip thrown %.1f cm, furthest %d ms after the hitstop' % (after[peak], round(peak * 1000 / 60))
        out.append(line)
    return out


def guard_response(frames, events):
    """For each guard press: frames until the sword tip first moves, and the swing that follows:
    how far the tip gets from where it was at the press, when, and when it has settled."""
    out = []
    by_frame = {int(r['frame']): r for r in frames}
    tip = lambda r: (f(r, 'p_tip_x') - f(r, 'p_x'), f(r, 'p_tip_y') - f(r, 'p_y'), f(r, 'p_tip_z') - f(r, 'p_z'))
    for e in events:
        n = int(e['frame'])
        if e['kind'] != 'guard_press' or n - 1 not in by_frame:
            continue
        # The press happened during frame n; the pose of frame n - 1 is the last one before it.
        start = tip(by_frame[n - 1])
        was_guarding = int(by_frame[n - 1]['p_guard'])
        moved = [math.dist(tip(by_frame[k]), start) for k in range(n, n + 30) if k in by_frame]
        if not moved:
            continue
        first = next((i for i, d in enumerate(moved) if d > 0.5), None)
        peak = max(range(len(moved)), key=lambda i: moved[i])
        settled = next((i for i in range(peak, len(moved)) if abs(moved[i] - moved[-1]) < 0.1 * max(moved[peak], 0.01)), None)
        out.append((n, was_guarding, first, moved[peak], peak, settled, moved[-1]))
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
    if frames and 'b_speed' in frames[0] and max(f(r, 'b_speed') for r in frames) > 50:
        for line in foot_slide(frames, 'b'):
            print('  ' + line)
    for name, seconds, travel, gap in attack_travel(frames, events):
        print('  %s: %.2f s, body travels %.0f cm, ends %.0f cm from the opponent (centre to centre)' % (name, seconds, travel, gap))
    shot = framing(frames)
    if shot:
        print('  framing: both whole on screen in %.0f%% of frames; boss height %.0f%% of the screen%s; player at x %.2f y %.2f, boss head at y %.2f (0 = left/top, 1 = right/bottom)' % (
            shot[0], shot[1], ' (%.0f%% at 2.5-3.5 m)' % shot[2] if shot[2] is not None else '', shot[3], shot[4], shot[5]))
    for n, who, outcome, p, b in hitstops(frames, events):
        print('  hit at frame %d on %s, %s: player frozen %d frames, boss %d frames (%.0f / %.0f ms)' % (n, who, outcome, p, b, p * DT * 1000, b * DT * 1000))
    if frames and 'blade_gap' in frames[0]:
        for line in contacts(frames, events):
            print('  ' + line)
    for n, was_guarding, first, peak, peak_at, settled, rest in guard_response(frames, events):
        print('  guard press at frame %d (%s): tip first moves %s frame(s) after the press; furthest %.1f cm at %.0f ms; settled at %s; rests %.1f cm from where it was' % (
            n, 'guard already up: the flick alone' if was_guarding else 'from the stance', first, peak, (peak_at + 1) * DT * 1000,
            '%.0f ms' % ((settled + 1) * DT * 1000) if settled is not None else 'not within 0.5 s', rest))


if __name__ == '__main__':
    for path in sys.argv[1:]:
        analyze(path)
