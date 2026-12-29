#!/usr/bin/env python3
"""Makes the roguelike's sounds and music from noise and tones (design 0044, D10).

Plain on purpose: they are made here, so they need no licence and no download, and better
ones replace them later. The same seed makes the same files, so running it again changes
nothing unless this script changes.

    python3 tools/make_sounds.py [scripts folder]

writes WAV files into the folder's sounds/ and music/ (by default the roguelike's).
"""

import math
import random
import struct
import sys
import wave
from pathlib import Path

RATE = 22050


def write(path: Path, samples: list[float]) -> None:
    """A mono 16-bit WAV, clipped to full scale."""
    path.parent.mkdir(parents=True, exist_ok=True)
    frames = b"".join(
        struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples
    )
    with wave.open(str(path), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(frames)


def envelope(n: int, attack: float, decay: float) -> list[float]:
    """Rises over `attack` seconds, then falls away exponentially over `decay`."""
    a = max(1, int(attack * RATE))
    out = []
    for i in range(n):
        if i < a:
            out.append(i / a)
        else:
            out.append(math.exp(-(i - a) / (decay * RATE)))
    return out


def low_pass(samples: list[float], cutoff: float) -> list[float]:
    """A one-pole low-pass: enough to colour noise."""
    k = 1 - math.exp(-2 * math.pi * cutoff / RATE)
    out, y = [], 0.0
    for s in samples:
        y += k * (s - y)
        out.append(y)
    return out


def normalise(samples: list[float], level: float) -> list[float]:
    top = max(abs(s) for s in samples) or 1.0
    return [s * level / top for s in samples]


def noise(rng: random.Random, seconds: float) -> list[float]:
    return [rng.uniform(-1, 1) for _ in range(int(seconds * RATE))]


def step(rng: random.Random, cutoff: float) -> list[float]:
    """A footstep: a short dull thud of filtered noise."""
    n = noise(rng, 0.09)
    e = envelope(len(n), 0.003, 0.018)
    return normalise(low_pass([a * b for a, b in zip(n, e)], cutoff), 0.7)


def swing(rng: random.Random) -> list[float]:
    """A sword's swing: noise swept up and down, a whoosh."""
    n = noise(rng, 0.22)
    out, y = [], 0.0
    for i, s in enumerate(n):
        t = i / len(n)
        cutoff = 300 + 2500 * math.sin(math.pi * t)
        k = 1 - math.exp(-2 * math.pi * cutoff / RATE)
        y += k * (s - y)
        out.append(y * math.sin(math.pi * t))
    return normalise(out, 0.6)


def shatter(rng: random.Random) -> list[float]:
    """Glass breaking: a bright crack, then tinkles at random."""
    n = len(noise(rng, 0.6))
    out = [0.0] * n
    crack = noise(rng, 0.05)
    for i, s in enumerate(crack):
        out[i] += s * math.exp(-i / (0.01 * RATE))
    for _ in range(14):
        start = rng.randrange(0, int(0.45 * RATE))
        hz = rng.uniform(2500, 6000)
        for i in range(int(0.12 * RATE)):
            if start + i < n:
                out[start + i] += (
                    0.4 * math.sin(2 * math.pi * hz * i / RATE) * math.exp(-i / (0.02 * RATE))
                )
    return normalise(out, 0.6)


def explosion(rng: random.Random) -> list[float]:
    """A blast: a deep rumble of noise that dies away slowly."""
    n = noise(rng, 1.4)
    e = envelope(len(n), 0.005, 0.35)
    body = low_pass(low_pass([a * b for a, b in zip(n, e)], 400), 250)
    return normalise(body, 0.9)


def bite(rng: random.Random) -> list[float]:
    """A bite: two quick crunches."""
    out = []
    for gap in (0.0, 0.07):
        out += [0.0] * int(gap * RATE)
        n = noise(rng, 0.05)
        e = envelope(len(n), 0.001, 0.012)
        out += low_pass([a * b for a, b in zip(n, e)], 1800)
    return normalise(out, 0.6)


def note(hz: float, seconds: float, level: float, decay: float, bright: float = 0.3) -> list[float]:
    """A plucked note: a sine and its octave, dying away."""
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        v = math.sin(2 * math.pi * hz * t) + bright * math.sin(4 * math.pi * hz * t)
        out.append(level * v * math.exp(-t / decay))
    return out


def mix_into(track: list[float], part: list[float], at: int) -> None:
    for i, s in enumerate(part):
        if at + i < len(track):
            track[at + i] += s


def hz(semitones_from_a3: int) -> float:
    return 220.0 * 2 ** (semitones_from_a3 / 12)


def dungeon() -> list[float]:
    """Slow and dark: a drone on A, and a few notes of A minor, 16 seconds, looping."""
    seconds = 16.0
    n = int(seconds * RATE)
    track = [0.0] * n
    for i in range(n):
        t = i / RATE
        swell = 0.6 + 0.4 * math.sin(2 * math.pi * t / seconds)
        track[i] += 0.18 * swell * (
            math.sin(2 * math.pi * hz(-12) * t) + 0.5 * math.sin(2 * math.pi * hz(-5) * t)
        )
    # A minor, two notes a bar at 60 beats a minute: A C E D, C B A E.
    melody = [0, 3, 7, 5, 3, 2, 0, -5]
    for k, semitones in enumerate(melody):
        mix_into(track, note(hz(semitones), 2.0, 0.25, 0.7), int(k * 2.0 * RATE))
    return normalise(track, 0.5)


def combat(rng: random.Random) -> list[float]:
    """Fast and urgent: drums and a driving bass at 140 beats a minute, 4 bars, looping."""
    beat = 60 / 140
    bars = 4
    n = int(bars * 4 * beat * RATE)
    track = [0.0] * n
    bass = [0, 0, 3, 0, -2, -2, 1, -2]  # in eighths, from A2
    for k in range(bars * 8):
        at = int(k * beat / 2 * RATE)
        mix_into(track, note(hz(-12 + bass[k % 8]), beat / 2, 0.3, 0.12, 0.6), at)
    for k in range(bars * 4):
        at = int(k * beat * RATE)
        kick = [0.6 * math.sin(2 * math.pi * (60 + 80 * math.exp(-i / 400)) * i / RATE)
                * math.exp(-i / (0.08 * RATE)) for i in range(int(0.2 * RATE))]
        mix_into(track, kick, at)
        if k % 2 == 1:
            snare = noise(rng, 0.12)
            e = envelope(len(snare), 0.001, 0.04)
            mix_into(track, [0.35 * a * b for a, b in zip(snare, e)], at)
    # A stab of A minor on each bar.
    for b in range(bars):
        for semitones in (0, 3, 7):
            mix_into(track, note(hz(semitones), beat, 0.12, 0.2, 0.5), int(b * 4 * beat * RATE))
    return normalise(track, 0.55)


def main() -> None:
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else (
        Path(__file__).resolve().parent.parent / "examples" / "roguelike" / "scripts"
    )
    rng = random.Random(44)  # design 0044
    sounds = folder / "sounds"
    for i, cutoff in enumerate((500, 650, 800), start=1):
        write(sounds / f"step{i}.wav", step(rng, cutoff))
    write(sounds / "swing.wav", swing(rng))
    write(sounds / "shatter.wav", shatter(rng))
    write(sounds / "explosion.wav", explosion(rng))
    write(sounds / "bite.wav", bite(rng))
    write(folder / "music" / "dungeon.wav", dungeon())
    write(folder / "music" / "combat.wav", combat(rng))


if __name__ == "__main__":
    main()
