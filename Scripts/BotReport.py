"""Sums up a bot battery (Scripts/BotRun.ps1) against the task's targets.

    python Scripts/BotReport.py [Saved/Telemetry]

Per profile: attempts, wins, deaths, mean seconds per attempt, the answers used, the share of deaths
each boss attack caused, and the share of the boss's attack time each series took.
"""
import os
import re
import sys

root = sys.argv[1] if len(sys.argv) > 1 else os.path.join('Saved', 'Telemetry')
SERIES_EXTRA = ('Repelled', 'Flinch', 'HitReact')
for profile in ('Perfect', 'Presser', 'Good', 'Deflector', 'Masher', 'Spammer', 'Turtle', 'Roller'):
    path = os.path.join(root, profile + '_detail.txt')
    if not os.path.exists(path):
        continue
    text = open(path, encoding='utf-8').read()
    head = dict(re.findall(r'(\w+)=(\d+)', text.splitlines()[0]))
    deaths = dict((k, int(v)) for k, v in re.findall(r'(\w+)=(\d+)', text.split('deaths_by_attack:')[1].split('\n')[0]))
    seconds = dict((k, float(v)) for k, v in re.findall(r'(\w+)=([\d.]+)', text.split('attack_seconds:')[1]))
    attempts = int(head.get('attempts', 0))
    print('%s: attempts %s, wins %s, deaths %s, %.0f s per attempt, heals %s' % (
        profile, attempts, head.get('wins'), head.get('deaths'), int(head.get('seconds', 0)) / max(attempts, 1), head.get('heals')))
    print('  answers: deflect %s, block %s, jump %s, dodge %s, counter %s, avoided %s' % tuple(head.get(k) for k in ('deflect', 'block', 'jump', 'dodge', 'counter', 'avoided')))
    extra = [line for line in text.splitlines() if line.startswith(('own_blows', 'series_cuts', 'pressure_answers'))]
    for line in extra:
        print('  ' + line)
    total_deaths = sum(deaths.values())
    if total_deaths:
        worst = max(deaths.items(), key=lambda kv: kv[1])
        print('  deaths by attack: %s; worst %s %.0f%%' % (', '.join('%s %d' % kv for kv in sorted(deaths.items())), worst[0], 100.0 * worst[1] / total_deaths))
    series = {}
    for name, value in seconds.items():
        if any(x in name for x in SERIES_EXTRA):
            continue
        base = name[:-2] if name.endswith('P2') else name
        series[base] = series.get(base, 0.0) + value
    total = sum(series.values())
    if total:
        worst = max(series.items(), key=lambda kv: kv[1])
        print('  series share of attack time: worst %s %.0f%% (%s)' % (worst[0], 100.0 * worst[1] / total, ', '.join('%s %.0f%%' % (k, 100.0 * v / total) for k, v in sorted(series.items()))))
