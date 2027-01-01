#!/usr/bin/env python3
"""Makes the showcase's backdrop pictures (design 0042, D11): a sky, far mountains and a
far cave wall, as PNG files in examples/sandbox/showcase/backdrops/; and the roguelike's
jungle (design 0071, D5) and blighted marsh (design 0072, D3), in
examples/roguelike/scripts/backdrops/. The roguelike's sky
and mountains are copies of the showcase's.

The pictures are checked in; this script is too, so they can be made again. It needs
nothing beyond Python: the PNGs are written with zlib. The same run writes the same bytes.

    python3 tools/make_backdrops.py
"""

from __future__ import annotations

import math
import random
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "examples" / "sandbox" / "showcase" / "backdrops"
ROGUELIKE = ROOT / "examples" / "roguelike" / "scripts" / "backdrops"

Pixel = tuple[int, int, int, int]


def write_png(path: Path, width: int, height: int, pixels: list[Pixel]) -> None:
    """Writes 8-bit RGBA, row by row from the top."""

    def chunk(kind: bytes, data: bytes) -> bytes:
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    rows = b"".join(
        b"\x00" + bytes(c for p in pixels[y * width:(y + 1) * width] for c in p)
        for y in range(height)
    )
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                     + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def mix(a: tuple[float, ...], b: tuple[float, ...], t: float) -> tuple[float, ...]:
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def byte(v: float) -> int:
    return max(0, min(255, round(v)))


def sky() -> tuple[int, int, list[Pixel]]:
    """A gradient, deep blue at the top to a pale haze at the bottom: 4 × 44."""
    width, height = 4, 44
    top, bottom = (40, 70, 140), (170, 190, 210)
    pixels: list[Pixel] = []
    for y in range(height):
        c = mix(top, bottom, (y / (height - 1)) ** 1.5)
        pixels += [(byte(c[0]), byte(c[1]), byte(c[2]), 255)] * width
    return width, height, pixels


def ridge(rng: random.Random, width: int, base: float, height: float) -> list[float]:
    """A ridge line that repeats across `width`: the sum of a few sines of whole periods."""
    waves = [(rng.randint(1, 3) * k, rng.uniform(0, 2 * math.pi), height / k)
             for k in (1, 2, 4, 8)]
    return [base - sum(a * (0.5 + 0.5 * math.sin(2 * math.pi * f * x / width + p))
                       for f, p, a in waves)
            for x in range(width)]


def mountains() -> tuple[int, int, list[Pixel]]:
    """Two ridges, the far one paler: 128 × 24, clear above them."""
    width, height = 128, 24
    rng = random.Random(42)
    far = ridge(rng, width, 14, 6)
    near = ridge(rng, width, 22, 5)
    pixels: list[Pixel] = []
    for y in range(height):
        for x in range(width):
            if y >= near[x]:
                pixels.append((52, 62, 78, 255))
            elif y >= far[x]:
                pixels.append((96, 108, 130, 255))
            else:
                pixels.append((0, 0, 0, 0))
    return width, height, pixels


def cave() -> tuple[int, int, list[Pixel]]:
    """Dark rock in blotches, which repeats both ways: 64 × 64."""
    size = 64
    rng = random.Random(7)
    spots = [(rng.uniform(0, size), rng.uniform(0, size), rng.uniform(4, 12),
              rng.uniform(-14, 14)) for _ in range(40)]
    pixels: list[Pixel] = []
    for y in range(size):
        for x in range(size):
            v = 0.0
            for sx, sy, r, d in spots:
                # The nearest copy of the spot, so the picture repeats with no seam.
                dx = min(abs(x - sx), size - abs(x - sx))
                dy = min(abs(y - sy), size - abs(y - sy))
                v += d * max(0.0, 1 - math.hypot(dx, dy) / r)
            v += rng.uniform(-3, 3)
            pixels.append((byte(58 + v), byte(52 + v), byte(48 + v), 255))
    return size, size, pixels


def jungle() -> tuple[int, int, list[Pixel]]:
    """Trunks under a canopy of leaves, in a green haze, which repeats across: 128 × 48."""
    width, height = 128, 48
    rng = random.Random(71)
    trunks = [(rng.uniform(0, width), rng.uniform(1.5, 4), rng.uniform(0.55, 1))
              for _ in range(14)]
    leaves = [(rng.uniform(0, width), rng.uniform(0, 18), rng.uniform(5, 12),
               rng.uniform(0.6, 1)) for _ in range(60)]
    haze_top, haze_bottom = (46, 70, 52), (70, 96, 66)
    pixels: list[Pixel] = []
    for y in range(height):
        for x in range(width):
            c = mix(haze_top, haze_bottom, y / (height - 1))
            for tx, half, shade in trunks:
                dx = min(abs(x - tx), width - abs(x - tx)) # the nearest copy: no seam
                if dx <= half:
                    c = mix(c, (30 * shade, 34 * shade, 26 * shade), 0.85)
            for lx, ly, r, shade in leaves:
                dx = min(abs(x - lx), width - abs(x - lx))
                if math.hypot(dx, (y - ly) * 1.4) <= r:
                    c = mix(c, (28 * shade, 64 * shade, 34 * shade), 0.9)
            v = rng.uniform(-3, 3)
            pixels.append((byte(c[0] + v), byte(c[1] + v), byte(c[2] + v), 255))
    return width, height, pixels


def blight() -> tuple[int, int, list[Pixel]]:
    """A dead marsh under a grey-violet haze: bare trees and reeds, which repeat across:
    128 × 48."""
    width, height = 128, 48
    rng = random.Random(72)
    trees = [(rng.uniform(0, width), rng.uniform(1, 2.5), rng.uniform(14, 30),
              rng.uniform(0.6, 1)) for _ in range(9)]
    reeds = [(rng.uniform(0, width), rng.uniform(3, 9)) for _ in range(70)]
    haze_top, haze_bottom = (54, 48, 62), (78, 74, 80)
    pixels: list[Pixel] = []
    for y in range(height):
        for x in range(width):
            c = mix(haze_top, haze_bottom, y / (height - 1))
            for tx, half, tall, shade in trees:
                dx = min(abs(x - tx), width - abs(x - tx)) # the nearest copy: no seam
                if dx <= half and y >= height - tall:
                    c = mix(c, (34 * shade, 30 * shade, 36 * shade), 0.85)
                # A bare branch or two, slanting up from the trunk.
                if y >= height - tall and abs(dx - (height - tall + 6 - y) * 0.8) < 0.7 \
                        and y < height - tall + 6:
                    c = mix(c, (34 * shade, 30 * shade, 36 * shade), 0.7)
            for rx, tall in reeds:
                dx = min(abs(x - rx), width - abs(x - rx))
                if dx < 0.5 and y >= height - tall:
                    c = mix(c, (66, 62, 56), 0.6)
            v = rng.uniform(-3, 3)
            pixels.append((byte(c[0] + v), byte(c[1] + v), byte(c[2] + v), 255))
    return width, height, pixels


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    for name, make in (("sky", sky), ("mountains", mountains), ("cave", cave)):
        width, height, pixels = make()
        write_png(OUT / f"{name}.png", width, height, pixels)
        print(f"{name}.png: {width} x {height}")
    ROGUELIKE.mkdir(parents=True, exist_ok=True)
    width, height, pixels = jungle()
    write_png(ROGUELIKE / "jungle.png", width, height, pixels)
    print(f"jungle.png: {width} x {height}")
    width, height, pixels = blight()
    write_png(ROGUELIKE / "blight.png", width, height, pixels)
    print(f"blight.png: {width} x {height}")


if __name__ == "__main__":
    main()
