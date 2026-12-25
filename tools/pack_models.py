"""Pack editable OBJ/MTL models into the runtime DNC1 format.

Run from the repository root after editing a model. The runtime consumes the
packed files so Android never needs to parse large text meshes at startup.
"""
import argparse
from array import array
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "models/packed-manifest.json"


def unit(v):
    length = math.sqrt(sum(x*x for x in v))
    return tuple(x/length for x in v) if length > 1e-12 else (0., 0., 0.)


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def pack(path):
    materials = {}
    name = ""
    for line in path.with_suffix(".mtl").read_text(encoding="utf-8", errors="replace").splitlines():
        t = line.split()
        if t[:1] == ["newmtl"]:
            name = t[1]
        elif t[:1] == ["Kd"] and name:
            materials[name] = tuple(map(float, t[1:4]))
    pos, norm, uv, colors, joints = [], [], [], [], []
    vertices, indices = array("f"), array("I")
    cache, smooth_normals, smooth_vertices = {}, {}, []
    dims, joint, smooth, color = None, 0., False, (1., 1., 1.)

    def ref(s, count):
        if not s:
            return -1
        n = int(s)
        return n-1 if n > 0 else count+n

    with path.open(encoding="utf-8", errors="replace") as source:
        for line in source:
            t = line.split()
            if not t:
                continue
            op = t[0]
            if op == "#":
                if t[1:2] == ["dimensions"] and not pos:
                    dims = tuple(map(float, t[2:5]))
                elif t[1:2] == ["joint_group"]:
                    joint = float(t[2])
                elif t[1:2] == ["joint"] and joints:
                    joints[-1] = float(t[2])
            elif op == "v":
                p = tuple(map(float, t[1:4]))
                if dims:
                    p = (p[0]/dims[0], p[1]/dims[1]-0.5, p[2]/dims[2])
                pos.append(p)
                colors.append(tuple(map(float, t[4:7])) if len(t) >= 7 else None)
                joints.append(joint)
            elif op == "vn":
                n = tuple(map(float, t[1:4]))
                if dims:
                    n = tuple(n[i]*dims[i] for i in range(3))
                norm.append(unit(n))
            elif op == "vt":
                uv.append(tuple(map(float, t[1:3])))
            elif op == "usemtl":
                color = materials.get(t[1], (1., 1., 1.))
            elif op == "s":
                smooth = t[1] not in ("off", "0")
            elif op == "f":
                face = []
                for token in t[1:]:
                    if token.startswith("#"):
                        break
                    parts = (token.split("/") + ["", ""])[:3]
                    face.append((ref(parts[0], len(pos)), ref(parts[1], len(uv)), ref(parts[2], len(norm))))
                for k in range(1, len(face)-1):
                    tri = (face[0], face[k], face[k+1])
                    area = cross(sub(pos[tri[1][0]], pos[tri[0][0]]), sub(pos[tri[2][0]], pos[tri[0][0]]))
                    normal = unit(area)
                    for p, u, n in tri:
                        c = colors[p] or color
                        key = (p, u, n, c, joint if not joints else joints[p])
                        if n < 0:
                            key += (("smooth", p) if smooth else normal,)
                        idx = cache.get(key)
                        if idx is None:
                            idx = len(vertices)//13
                            cache[key] = idx
                            tex = uv[u] if u >= 0 else (0., 0.)
                            vertices.extend((*pos[p], *(norm[n] if n >= 0 else normal), *tex, *c, joints[p], 1.))
                            if n < 0 and smooth:
                                smooth_vertices.append((idx, p))
                        if n < 0 and smooth:
                            old = smooth_normals.get(p, (0., 0., 0.))
                            smooth_normals[p] = tuple(old[i]+area[i] for i in range(3))
                        indices.append(idx)
    for idx, p in smooth_vertices:
        vertices[idx*13+3:idx*13+6] = array("f", unit(smooth_normals[p]))
    if not indices or len(vertices)//13 > 1000000:
        raise ValueError(f"Unsupported mesh {path}")
    if sys.byteorder != "little":
        vertices.byteswap()
        indices.byteswap()
    return struct.pack("<4sII", b"DNC1", len(vertices)//13, len(indices)) + vertices.tobytes() + indices.tobytes()


def digest(data):
    return hashlib.sha256(data).hexdigest()

def source_digest(path):
    # Git checks out OBJ and MTL with LF on all platforms.
    return digest(path.read_bytes().replace(b"\r\n", b"\n"))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    paths = sorted((ROOT/"models").rglob("*.obj"))
    if args.check:
        manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
        assert set(manifest) == {p.relative_to(ROOT).as_posix() for p in paths}
        for p in paths:
            key = p.relative_to(ROOT).as_posix()
            record = manifest[key]
            assert source_digest(p) == record["obj"], key
            assert source_digest(p.with_suffix(".mtl")) == record["mtl"], key
            assert digest(p.with_suffix(".bin").read_bytes()) == record["packed"], key
        print(f"Checked {len(paths)} packed meshes")
        return
    manifest = {}
    for p in paths:
        data = pack(p)
        p.with_suffix(".bin").write_bytes(data)
        manifest[p.relative_to(ROOT).as_posix()] = {
            "obj": source_digest(p), "mtl": source_digest(p.with_suffix(".mtl")),
            "packed": digest(data)}
        print(p.relative_to(ROOT), len(data), flush=True)
    MANIFEST.write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf-8")


if __name__ == "__main__":
    main()
