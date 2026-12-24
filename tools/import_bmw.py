"""Make a lower-detail OBJ from the licensed BMW source archive.

Vertices are clustered on a grid. Material assignments and face winding are
preserved. This is an offline conversion of the source, not a model generator.
"""
from collections import defaultdict
from io import TextIOWrapper
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1] / 'models/imported/bmw'
GRID = 3.0


def convert():
    clusters = {}
    totals = []
    vertex_ids = []
    faces = defaultdict(list)
    with ZipFile(ROOT / 'source.zip') as archive:
        material_text = archive.read('bmw.mtl').decode('utf-8')
        (ROOT / 'model.mtl').write_text('\n'.join(line.rstrip() for line in material_text.splitlines())+'\n', encoding='utf-8')
        with archive.open('bmw.obj') as raw, TextIOWrapper(raw, encoding='utf-8') as source:
            material = 'CarShellNew'
            for line in source:
                fields = line.split()
                if not fields:
                    continue
                if fields[0] == 'v':
                    p = tuple(map(float, fields[1:4]))
                    key = tuple(round(v / GRID) for v in p)
                    if key not in clusters:
                        clusters[key] = len(totals)
                        totals.append([0., 0., 0., 0])
                    i = clusters[key]
                    for k in range(3):
                        totals[i][k] += p[k]
                    totals[i][3] += 1
                    vertex_ids.append(i)
                elif fields[0] == 'usemtl':
                    material = fields[1]
                elif fields[0] == 'f':
                    refs = [int(token.split('/')[0]) for token in fields[1:]]
                    ids = [vertex_ids[r - 1 if r > 0 else len(vertex_ids) + r] for r in refs]
                    for j in range(1, len(ids) - 1):
                        tri = (ids[0], ids[j], ids[j+1])
                        if len(set(tri)) == 3:
                            faces[material].append(tri)
    scale = 4.4 / 594.03
    vertices = []
    for x, y, z, count in totals:
        x, y, z = x/count, y/count, z/count
        vertices.append(((z+2.164)*scale, (y+7.25)*scale, -(x-22.205)*scale))
    lines = ['# Lower-detail BMW from source.zip; see source.json.',
             '# dimensions 2.0 1.48 4.4', 'mtllib model.mtl', 's 1']
    lines.extend('v ' + ' '.join(f'{v:.6f}' for v in p) for p in vertices)
    for material, triangles in faces.items():
        lines.append('usemtl ' + material)
        for a, b, c in triangles:
            u = [vertices[b][i]-vertices[a][i] for i in range(3)]
            v = [vertices[c][i]-vertices[a][i] for i in range(3)]
            cross = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
            if sum(t*t for t in cross) < 1e-15:
                continue
            lines.append(f'f {a+1} {b+1} {c+1}')
    (ROOT / 'model.obj').write_text('\n'.join(lines)+'\n', encoding='utf-8')
    print('BMW clustered vertices', len(vertices), 'triangles', sum(map(len, faces.values())))


if __name__ == '__main__':
    convert()
