"""Build lightweight traffic paths from the checked-in OSM road ways."""
from pathlib import Path
import math
import xml.etree.ElementTree as ET
from import_osm import ROOT, BBOX, ROADS, xy, clip

root = ET.parse(ROOT/'source.osm').getroot()
nodes = {n.get('id'): xy(float(n.get('lon')), float(n.get('lat'))) for n in root.findall('node')}
lo, hi = xy(BBOX[0], BBOX[3]), xy(BBOX[2], BBOX[1])
routes = []
for way in root.findall('way'):
    tags = {t.get('k'): t.get('v') for t in way.findall('tag')}
    road = tags.get('highway')
    if road not in ROADS or ROADS[road] < 5.5:
        continue
    pts = [nodes[n.get('ref')] for n in way.findall('nd') if n.get('ref') in nodes]
    pieces, current = [], []
    for a, b in zip(pts, pts[1:]):
        segment = clip(a, b, lo, hi)
        if not segment:
            if current: pieces.append(current); current = []
            continue
        a, b = segment
        if math.dist(a, b) < 0.5:
            continue
        if current and math.dist(current[-1], a) > 0.1:
            pieces.append(current); current = []
        if not current: current.append(a)
        current.append(b)
    if current: pieces.append(current)
    for piece in pieces:
        length = sum(math.dist(a, b) for a, b in zip(piece, piece[1:]))
        if length >= 40 and len(piece) <= 10000:
            routes.append((int(way.get('id')), ROADS[road], piece))
lines = ['DESI_TRAFFIC 1']
for key, width, points in routes:
    coords = ' '.join(f'{x:.3f} {z:.3f}' for x, z in points)
    lines.append(f'route {key} {width:.1f} {len(points)} {coords}')
(ROOT/'traffic.routes').write_text('\n'.join(lines)+'\n', encoding='utf-8')
print('Built', len(routes), 'traffic routes')
