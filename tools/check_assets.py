"""Validate the checked-in OBJ and MTL source files without generating assets."""

from pathlib import Path
import math
import sys

ROOT = Path(__file__).resolve().parents[1]


def check(path):
    errors = []
    vertices = []
    materials = set()
    uses = []
    faces = 0
    mtl = path.with_suffix('.mtl')
    if not mtl.is_file():
        return [f'{path}: missing matching MTL']
    for line in mtl.read_text(encoding='utf-8').splitlines():
        fields = line.split()
        if len(fields) == 2 and fields[0] == 'newmtl':
            materials.add(fields[1])
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        fields = line.split()
        if not fields or fields[0].startswith('#'):
            continue
        try:
            if fields[0] == 'v':
                point = tuple(map(float, fields[1:4]))
                if len(point) != 3 or not all(map(math.isfinite, point)):
                    raise ValueError('invalid vertex')
                vertices.append(point)
            elif fields[0] == 'mtllib' and fields[1] != mtl.name:
                raise ValueError('unexpected material library')
            elif fields[0] == 'usemtl':
                uses.append((number, fields[1]))
            elif fields[0] == 'f':
                indices = [int(field.split('/')[0]) for field in fields[1:]]
                indices = [i - 1 if i > 0 else len(vertices) + i for i in indices]
                if len(indices) < 3 or len(set(indices)) != len(indices):
                    raise ValueError('invalid or repeated face index')
                if any(i < 0 or i >= len(vertices) for i in indices):
                    raise ValueError('face index out of range')
                a = vertices[indices[0]]
                for j in range(1, len(indices) - 1):
                    b, c = vertices[indices[j]], vertices[indices[j + 1]]
                    u = tuple(b[k] - a[k] for k in range(3))
                    v = tuple(c[k] - a[k] for k in range(3))
                    cross = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
                    if sum(x*x for x in cross) < 1e-16:
                        raise ValueError('degenerate triangle in face')
                faces += 1
        except (ValueError, IndexError) as error:
            errors.append(f'{path.relative_to(ROOT)}:{number}: {error}')
    for number, name in uses:
        if name not in materials:
            errors.append(f'{path.relative_to(ROOT)}:{number}: unknown material {name}')
    if not faces:
        errors.append(f'{path.relative_to(ROOT)}: no faces')
    return errors


if __name__ == '__main__':
    files = sorted((ROOT / 'models').rglob('*.obj'))
    errors = [error for path in files for error in check(path)]
    if not files or errors:
        print('\n'.join(errors) or 'No OBJ files found', file=sys.stderr)
        sys.exit(1)
    print(f'Validated {len(files)} OBJ/MTL pairs')
