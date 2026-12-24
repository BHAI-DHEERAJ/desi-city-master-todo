"""Validate the packaged OpenStreetMap feature database without modifying it."""
from collections import Counter
from pathlib import Path
import math

path = Path(__file__).resolve().parents[1] / 'maps/osm/mumbai_worli/city.features'
lines = path.read_text(encoding='utf-8').splitlines()
assert lines[0] == 'DESI_CITY 1'
label, *bounds = lines[1].split()
assert label == 'bounds' and len(bounds) == 4
x0, z0, x1, z1 = map(int, bounds)
counts = Counter()
features = []
water = set()
for line in lines[2:]:
    kind, *values = line.split()
    counts[kind] += 1
    if kind == 'watercell':
        x, z = map(int, values)
        assert x0 <= x <= x1 and z0 <= z <= z1, line
        water.add((x, z))
        continue
    assert kind in ('road', 'bridge', 'building', 'park', 'water'), line
    x, z, w, d, h, yaw = map(float, values)
    assert all(map(math.isfinite, (x, z, w, d, h, yaw))), line
    assert x0 <= math.floor(x / 32) <= x1 and z0 <= math.floor(z / 32) <= z1, line
    assert 0 < w <= 10000 and 0 < d <= 10000 and 0 <= h <= 100, line
    features.append((kind, x, z, w, d, yaw))
assert all(counts[k] for k in ('road', 'bridge', 'building', 'watercell'))
for kind, x, z, w, d, yaw in features:
    if kind != 'building':
        continue
    ex = (abs(math.cos(yaw))*w + abs(math.sin(yaw))*d)/2
    ez = (abs(math.sin(yaw))*w + abs(math.cos(yaw))*d)/2
    assert not (abs(8-x) < ex+0.32 and abs(8-z) < ez+0.32), 'Mumbai spawn in building'
assert (0, 0) not in water, 'Mumbai spawn in water'
def free(x, z, radius):
    if (math.floor(x/32), math.floor(z/32)) in water:
        return False
    for kind, fx, fz, w, d, yaw in features:
        if kind != 'building':
            continue
        ex = (abs(math.cos(yaw))*w + abs(math.sin(yaw))*d)/2
        ez = (abs(math.sin(yaw))*w + abs(math.cos(yaw))*d)/2
        dx, dz = max(abs(x-fx)-ex, 0), max(abs(z-fz)-ez, 0)
        if dx*dx+dz*dz < radius*radius:
            return False
    return True
assert any(all(free(x+delta, 8, 0.88) for delta in (-1.25, 0, 1.25))
           for x in (11, 5)), 'No room for starter vehicle'
print('Validated city features', dict(counts))
