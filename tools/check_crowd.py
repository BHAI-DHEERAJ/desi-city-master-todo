"""Check source provenance and packaged crowd assets without Pillow."""
from pathlib import Path
import hashlib
import json
import struct

root = Path(__file__).resolve().parents[1]
catalog = (root/'include/desi/crowd_catalog.hpp').read_text(encoding='utf-8')
folders = sorted(p for p in (root/'models/crowd').iterdir() if p.is_dir())
assert len(folders) == 24
for folder in folders:
    assert f'"{folder.name}"' in catalog, folder
    meta = json.loads((folder/'source.json').read_text(encoding='utf-8-sig'))
    assert meta['license'] == 'CC0 1.0' and meta['page'].startswith('https://mint.gg/'), folder
    assert hashlib.sha256((folder/'source.glb').read_bytes()).hexdigest() == meta['sha256'], folder
    for name in ('near.bin', 'far.bin'):
        data = (folder/name).read_bytes()
        magic, vertices, indices = struct.unpack_from('<4sII', data)
        assert magic == b'DNC1' and vertices and indices and indices % 3 == 0, folder
        assert len(data) == 12 + vertices*52 + indices*4, folder
    for name in ('color.ppm', 'normal.ppm'):
        with (folder/name).open('rb') as image:
            assert image.readline() == b'P6\n', folder
            w, h = map(int, image.readline().split())
            assert image.readline() == b'255\n' and len(image.read()) == w*h*3, folder
print('Validated', len(folders), 'CC0 crowd sources and runtime assets')
