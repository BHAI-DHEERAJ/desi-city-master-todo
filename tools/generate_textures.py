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


def value_noise(x, y, period):
    """Periodic, smoothly interpolated noise for seamless surface detail."""
    def lattice(i, j):
        n = ((i % period)*374761393 + (j % period)*668265263 + 1274126177) & 0xffffffff
        n = ((n ^ (n >> 13))*1274126177) & 0xffffffff
        return ((n ^ (n >> 16)) & 65535)/32767.5 - 1
    x, y = x*period/SIZE, y*period/SIZE
    i, j = math.floor(x), math.floor(y)
    u, v = x-i, y-j
    u, v = u*u*(3-2*u), v*v*(3-2*v)
    a = lattice(i,j)*(1-u) + lattice(i+1,j)*u
    b = lattice(i,j+1)*(1-u) + lattice(i+1,j+1)*u
    return a*(1-v)+b*v


def pixel(kind, x, y, rng):
    grain = rng.uniform(-1, 1)
    noise = 0.6*tile_noise(x, y) + 0.4*value_noise(x,y,8)
    detail = value_noise(x,y,32)
    if kind == "surface":
        v = 125 + 12*noise + 10*detail + 12*grain
        return v, v, v
    if kind == "ground":
        v = 18*noise + 10*detail + 12*grain
        return 102+v, 115+v, 76+v*0.7
    if kind == "road":
        v = 10*noise + 8*detail + 15*grain
        if rng.random() < 0.06:
            v += 22
        return 60+v, 64+v, 67+v
    if kind == "concrete":
        v = 13*noise + 7*detail + 9*grain
        if x % 64 < 2 or y % 64 < 2:
            v -= 24
        return 176+v, 170+v, 155+v
    if kind == "glass":
        v = 22*noise + 5*detail + 4*grain + y*0.15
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
            return 108, 101, 85
        v = (yy-10)*0.75 + (x//64 % 3)*4 + grain*3
        if ((x//64)+(y//49)*3) % 5 == 0 and yy % 4 == 0:
            v += 11
        return 50+v, 85+v, 100+v
    v = 9*noise+5*detail+5*grain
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
    for kind in ("ground", "road", "facade", "concrete", "glass", "surface"):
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
