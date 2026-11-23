"""Press-timing report from exchange logs (Saved/Telemetry/*_exchanges.csv).

Usage:
  python Scripts/AnalyzeOffsets.py                 newest Human_* session
  python Scripts/AnalyzeOffsets.py --all-human     every Human_* session together
  python Scripts/AnalyzeOffsets.py path/to/file.csv [more.csv]

Answers three questions:
  1. Where do presses land relative to contact (offset = press time - contact time, ms)?
  2. Would a grace period of 1 or 2 frames after contact rescue a meaningful share of hits?
  3. Which Good-bot parameters reproduce this player?
"""
import csv
import glob
import math
import os
import statistics
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TELEMETRY = os.path.join(ROOT, "Saved", "Telemetry")
FRAME_MS = 1000.0 / 60.0
# The bot's injected input is read one frame late and its decision is quantised to frames.
BOT_INPUT_LATENCY_MS = 25.0
# Cue-to-contact interval per attack, seconds: what the player counts through. A1 mixes 0.45 and 0.40.
INTERVALS = {"A1_Series": 0.42, "A2_Overhead": 0.60}


def pick_files(args):
    if args and args[0] != "--all-human":
        return args
    sessions = sorted(glob.glob(os.path.join(TELEMETRY, "Human_*_exchanges.csv")), key=os.path.getmtime)
    if not sessions:
        sys.exit("No human sessions in Saved/Telemetry. Play the greybox map once (not as a bot) and quit.")
    return sessions if args else sessions[-1:]


def load(paths):
    """One record per strike. A late_press row replaces the hit row it amends."""
    strikes = {}
    for path in paths:
        with open(path, newline="") as handle:
            for row in csv.DictReader(handle):
                strikes[(path, row["time"])] = row
    return list(strikes.values())


def histogram(values, low, high, step):
    lines = []
    for start in range(low, high, step):
        count = sum(1 for v in values if start <= v < start + step)
        lines.append("  %5d..%-5d %4d %s" % (start, start + step, count, "#" * count))
    return "\n".join(lines)


def main():
    paths = pick_files(sys.argv[1:])
    strikes = load(paths)
    total = len(strikes)
    if total == 0:
        sys.exit("The log has no strikes.")
    print("Files: " + ", ".join(os.path.basename(p) for p in paths))
    print("Strikes: %d" % total)

    by_outcome = {}
    for row in strikes:
        by_outcome[row["outcome"]] = by_outcome.get(row["outcome"], 0) + 1
    for outcome, count in sorted(by_outcome.items()):
        print("  %-15s %4d  %5.1f%%" % (outcome, count, 100.0 * count / total))

    pressed = [row for row in strikes if row["had_press"] == "1"]
    # Presses far from contact are a held guard or an unrelated tap, not a timing attempt.
    attempts = [float(row["offset_ms"]) for row in pressed if -400.0 <= float(row["offset_ms"]) <= 150.0]
    if len(attempts) < 2:
        sys.exit("Too few timed presses to analyse.")

    mean = statistics.mean(attempts)
    deviation = statistics.stdev(attempts)
    print("\n1. Offsets of timed presses (n=%d): mean %.0f ms, sd %.0f ms, median %.0f ms" % (
        len(attempts), mean, deviation, statistics.median(attempts)))
    print("   Negative = before contact. Perfect window is -150..0, late is -230..-150.")
    print(histogram(attempts, -400, 150, 25))

    print("\n2. Grace after contact")
    hits = by_outcome.get("Hit", 0)
    for frames in (1, 2, 3):
        limit = frames * FRAME_MS
        rescued = sum(1 for row in pressed if row["outcome"] == "Hit" and 0.0 < float(row["offset_ms"]) <= limit)
        print("   %d frame(s), %.0f ms: %d of %d hits rescued (%.1f%% of hits, %.1f%% of all strikes)" % (
            frames, limit, rescued, hits, 100.0 * rescued / hits if hits else 0.0, 100.0 * rescued / total))
    never = sum(1 for row in strikes if row["outcome"] == "Hit" and row["had_press"] == "0")
    early = sum(1 for row in pressed if row["outcome"] == "Hit" and float(row["offset_ms"]) < -230.0)
    print("   Hits with no press at all: %d. Hits pressed too early (before the late window): %d." % (never, early))
    print("   Read it this way: grace is worth adding only if the rescued share is large AND the")
    print("   offsets above are centred well before contact, so the late ones are honest near misses.")
    print("   If the whole distribution sits near zero, the player is aiming at contact: fix the cue, not the window.")

    print("\n3. Good-bot parameters for this player")
    per_attack = {}
    for row in pressed:
        offset = float(row["offset_ms"])
        if -400.0 <= offset <= 150.0:
            per_attack.setdefault(row["attack"], []).append(offset)
    spreads = {}
    for attack, values in sorted(per_attack.items()):
        if len(values) >= 2:
            spreads[attack] = statistics.stdev(values)
            print("   %-12s n=%3d  mean %5.0f ms  sd %4.0f ms" % (attack, len(values), statistics.mean(values), spreads[attack]))

    aim_lead = max(0.0, -mean - BOT_INPUT_LATENCY_MS) / 1000.0
    motor = deviation / 1000.0
    interval_noise = 0.0
    if all(attack in spreads for attack in INTERVALS):
        short, long_ = INTERVALS["A1_Series"], INTERVALS["A2_Overhead"]
        slope = (spreads["A2_Overhead"] ** 2 - spreads["A1_Series"] ** 2) / (long_ ** 2 - short ** 2)
        if slope > 0.0:
            # sd^2 = motor^2 + (interval_noise * interval)^2, solved from the two attacks.
            interval_noise = math.sqrt(slope) / 1000.0
            motor = math.sqrt(max(0.0, spreads["A1_Series"] ** 2 - slope * short ** 2)) / 1000.0
    print("   AimLead       %.3f s   (mean offset, minus %.0f ms the bot's input path adds)" % (aim_lead, BOT_INPUT_LATENCY_MS))
    print("   MotorNoise    %.3f s" % motor)
    print("   IntervalNoise %.3f   (0 = spread does not grow with the wait)" % interval_noise)
    print("   Put these into the Good row in Source/Duel/Bot/PlayerBotController.cpp.")


if __name__ == "__main__":
    main()
