"""Convert the checked-in CC0 static human GLBs into compact animated meshes.

Offline dependency: Pillow. The runtime has no Python or Pillow dependency.
The low detail mesh clusters nearby vertices while preserving UV seams.
"""
from collections import defaultdict
from io import BytesIO
from pathlib import Path
import hashlib
import json
import math
import struct
from PIL import Image
from import_glb import Glb, point, normal, cross, unit

ROOT = Path(__file__).resolve().parents[1] / 'models/crowd'
DIM = (0.94, 1.91, 0.52)
VERTEX = struct.Struct('<13f')


def smooth(a, b, x):
    t = max(0., min(1., (x-a)/(b-a)))
    return t*t*(3-2*t)


def joint(p):
    # Positions are in normalized model space. Blend at hips and shoulders.
    x, y, z = p
    h = y+0.5
    if h < 0.54:
        return (1 if x < 0 else 2), 1-smooth(0.31, 0.54, h)
    side = abs(x)
    weight = smooth(0.21, 0.40, side) * (1-smooth(0.74, 0.85, h)) * smooth(0.39, 0.51, h)
    return ((3 if x < 0 else 4), weight) if weight > 0.001 else (0, 0.)


def write_mesh(path, vertices, faces):
    with path.open('wb') as out:
        out.write(struct.pack('<4sII', b'DNC1', len(vertices), len(faces)*3))
        for v in vertices:
            out.write(VERTEX.pack(*v))
        for face in faces:
            out.write(struct.pack('<III', *face))


def reduce_mesh(vertices, faces):
    groups, sums, remap = {}, [], []
    for v in vertices:
        p, uv = v[:3], v[6:8]
        # Cluster in metres, with separate bins at texture seams and joints.
        key = tuple(round(p[i]*DIM[i]/0.055) for i in range(3))
        key += tuple(round(t*12) for t in uv) + (int(v[11]),)
        if key not in groups:
            groups[key] = len(sums)
            sums.append(([0.]*13, 0))
        index = groups[key]
        accum, count = sums[index]
        for i, value in enumerate(v):
            accum[i] += value
        sums[index] = (accum, count+1)
        remap.append(index)
    result = []
    for accum, count in sums:
        v = [x/count for x in accum]
        v[3:6] = unit(v[3:6])
        result.append(v)
    triangles, seen = [], set()
    for face in faces:
        tri = tuple(remap[i] for i in face)
        key = tuple(sorted(tri))
        if len(set(tri)) < 3 or key in seen:
            continue
        seen.add(key)
        a, b, c = (result[i][:3] for i in tri)
        n = cross(tuple(b[i]-a[i] for i in range(3)), tuple(c[i]-a[i] for i in range(3)))
        if sum(x*x for x in n) > 1e-14:
            triangles.append(tri)
    return result, triangles


def convert(folder):
    meta = json.loads((folder/'source.json').read_text(encoding='utf-8-sig'))
    source = folder/'source.glb'
    assert hashlib.sha256(source.read_bytes()).hexdigest() == meta['sha256'].lower()
    glb = Glb(source)
    d = glb.doc
    assert not d.get('skins'), 'This importer expects static standing models'
    materials = d['materials']
    texture_ids = {m.get('pbrMetallicRoughness', {}).get('baseColorTexture', {}).get('index') for m in materials}-{None}
    assert len(texture_ids) == 1, 'Expected one base-color texture'
    image = d['images'][d['textures'][next(iter(texture_ids))]['source']]
    tex = Image.open(BytesIO(glb.view(image['bufferView']))).convert('RGB')
    tex.thumbnail((510, 510), Image.Resampling.LANCZOS)
    # Flip for OpenGL and pad with white for untextured material factors.
    padded = Image.new('RGB', (tex.width+2, tex.height+2), 'white')
    padded.paste(tex, (1, 1))
    padded = padded.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    (folder/'color.ppm').write_bytes(f'P6\n{padded.width} {padded.height}\n255\n'.encode()+padded.tobytes())
    normal_id = materials[0]['normalTexture']['index']
    normal_image = d['images'][d['textures'][normal_id]['source']]
    normal_tex = Image.open(BytesIO(glb.view(normal_image['bufferView']))).convert('RGB')
    normal_tex.thumbnail((384, 384), Image.Resampling.LANCZOS)
    normal_tex = normal_tex.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    (folder/'normal.ppm').write_bytes(f'P6\n{normal_tex.width} {normal_tex.height}\n255\n'.encode()+normal_tex.tobytes())
    parts = []
    for ni, world in glb.worlds().items():
        node = d['nodes'][ni]
        if 'mesh' not in node:
            continue
        for prim in d['meshes'][node['mesh']]['primitives']:
            assert prim.get('mode', 4) == 4
            attrs = prim['attributes']
            pos = glb.accessor(attrs['POSITION'])
            indices = [x[0] for x in glb.accessor(prim['indices'])] if 'indices' in prim else list(range(len(pos)))
            normals = glb.accessor(attrs['NORMAL'])
            uv = glb.accessor(attrs['TEXCOORD_0'])
            color = materials[prim.get('material', 0)].get('pbrMetallicRoughness', {}).get('baseColorFactor', [1, 1, 1, 1])[:3]
            verts = []
            for p, n, t in zip(pos, normals, uv):
                p, n = point(world, p), normal(world, n)
                # glTF faces +Z, while the game character faces -Z.
                verts.append(((-p[0], p[1], -p[2]), (-n[0], n[1], -n[2]), t))
            parts.append((verts, indices, color))
    points = [v[0] for verts, _, _ in parts for v in verts]
    lo = [min(p[i] for p in points) for i in range(3)]
    hi = [max(p[i] for p in points) for i in range(3)]
    scale = 1.91/(hi[1]-lo[1])
    center = ((lo[0]+hi[0])/2, lo[1], (lo[2]+hi[2])/2)
    vertices, faces = [], []
    for verts, indices, color in parts:
        offset = len(vertices)
        for p, n, uv in verts:
            q = tuple((p[i]-center[i])*scale/DIM[i]-(0.5 if i == 1 else 0) for i in range(3))
            n = unit(tuple(n[i]*DIM[i] for i in range(3)))
            group, weight = joint(q)
            u = (1+uv[0]*(padded.width-2))/padded.width
            v = (1+uv[1]*(padded.height-2))/padded.height
            vertices.append((*q, *n, u, v, *color, float(group), weight))
        faces.extend(tuple(offset+indices[i+j] for j in range(3)) for i in range(0, len(indices), 3))
    write_mesh(folder/'near.bin', vertices, faces)
    low, tris = reduce_mesh(vertices, faces)
    write_mesh(folder/'far.bin', low, tris)
    print(folder.name, len(vertices), len(faces), 'near,', len(tris), 'far')


if __name__ == '__main__':
    for directory in sorted(ROOT.iterdir()):
        if directory.is_dir():
            convert(directory)
