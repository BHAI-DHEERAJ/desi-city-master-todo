"""Generate original, deterministic RGB PPM textures. No external packages needed."""
import argparse
import math
import random
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SIZE = 256


def clamp(value):
    return max(0, min(255, round(value)))


def tile_noise(x, y):
    a, b = 2 * math.pi * x / SIZE, 2 * math.pi * y / SIZE
    return (math.sin(3*a+2*b) + math.cos(5*a-4*b) +
            0.5*math.sin(11*a+7*b)) / 2.5


def pixel(kind, x, y, rng):
    grain = rng.uniform(-1, 1)
    noise = tile_noise(x, y)
    if kind == "ground":
        v = 9*noise + 9*grain
        return 100+v, 116+v, 77+v*0.7
    if kind == "road":
        v = 5*noise + 10*grain
        if rng.random() < 0.035:
            v += 18
        return 63+v, 68+v, 72+v
    if kind == "concrete":
        v = 7*noise + 7*grain
        if x % 64 < 2 or y % 64 < 2:
            v -= 16
        return 173+v, 167+v, 150+v
    if kind == "glass":
        v = 15*noise + 7*grain + y*0.15
        return 61+v, 102+v, 119+v
    # Four floors of windows above a shaded street-level shopfront.
    if y < 58:
        cell = x % 64
        if 44 <= y < 53:
            return (186, 104, 53) if (x//8) % 2 else (222, 173, 93)
        if y >= 53:
            return 88, 70, 52
        if 7 < cell < 57 and 4 < y < 42:
            v = y*0.4 + grain*4
            return 48+v, 78+v, 88+v
        return 137+grain*4, 119+grain*4, 96+grain*4
    xx, yy = x % 64, (y-58) % 49
    if yy < 3:
        return 118, 108, 91
    if 12 <= xx < 52 and 10 <= yy < 39:
        if xx in (12, 13, 31, 32, 50, 51) or yy in (10, 11, 37, 38):
            return 94, 90, 78
        v = (yy-10)*0.75 + (x//64 % 3)*4 + grain*3
        return 50+v, 85+v, 100+v
    v = 4*noise+4*grain
    return 183+v, 162+v, 131+v


def generate(kind):
    rng = random.Random(1207)
    pixels = bytearray()
    # Rows start at the lower edge to match the renderer's UV coordinates.
    for y in range(SIZE):
        for x in range(SIZE):
            pixels.extend(clamp(c) for c in pixel(kind, x, y, rng))
    return f"P6\n{SIZE} {SIZE}\n255\n".encode("ascii") + pixels


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    directory = ROOT / "textures"
    if not args.check:
        directory.mkdir(parents=True, exist_ok=True)
    for kind in ("ground", "road", "facade", "concrete", "glass"):
        path = directory / f"{kind}.ppm"
        data = generate(kind)
        if args.check:
            if not path.exists() or path.read_bytes() != data:
                raise SystemExit(f"Texture differs from generator: {path}")
        else:
            path.write_bytes(data)
        print(f"{'Checked' if args.check else 'Wrote'} {path.name}")


if __name__ == "__main__":
    main()
