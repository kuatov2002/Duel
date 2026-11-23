"""Generates the placeholder outcome sounds (own work, no licence needed).

Each outcome must be told apart by ear alone, so they differ in pitch and texture:
perfect = bright ring, late = dull clank, guard = low thud, hit = heavy low thump.
Run: python Scripts/MakePlaceholderSounds.py  ->  SourceAudio/*.wav
"""
import math
import os
import random
import struct
import wave

RATE = 44100
OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "SourceAudio")


def render(name, seconds, partials, noise=0.0, decay=18.0, lowpass=1.0):
    """partials: (frequency, amplitude) pairs. lowpass: 1 = none, smaller = darker noise."""
    rng = random.Random(name)  # same file every run
    samples = []
    smoothed = 0.0
    for i in range(int(seconds * RATE)):
        t = i / RATE
        envelope = math.exp(-decay * t)
        value = sum(a * math.sin(2 * math.pi * f * t) for f, a in partials)
        smoothed += lowpass * (rng.uniform(-1, 1) - smoothed)
        value += noise * smoothed
        samples.append(value * envelope)
    peak = max(abs(s) for s in samples) or 1.0
    with wave.open(os.path.join(OUT_DIR, name + ".wav"), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(b"".join(struct.pack("<h", int(s / peak * 0.8 * 32767)) for s in samples))


os.makedirs(OUT_DIR, exist_ok=True)
render("SFX_PerfectDeflect", 0.45, [(2350, 1.0), (3520, 0.6), (5280, 0.3)], noise=0.15, decay=11.0)
render("SFX_LateDeflect", 0.25, [(880, 1.0), (1170, 0.5)], noise=0.5, decay=22.0, lowpass=0.4)
render("SFX_Guard", 0.22, [(170, 1.0), (255, 0.4)], noise=0.6, decay=26.0, lowpass=0.08)
# A hit on a body needs weight: most of its energy sits below 200 Hz, with a short dull crack on top.
render("SFX_Hit", 0.42, [(55, 1.0), (82, 0.9), (124, 0.5)], noise=0.45, decay=11.0, lowpass=0.1)
