"""Validate the streamed Miami tiles and their filtered OSM source."""
import gzip
import hashlib
import json
import math
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "maps/osm/miami"
COUNTS = Counter()
assert (DATA/"source.osm.gz").is_file()
with gzip.open(DATA/"source.osm.gz", "rb") as f:
    assert b"<osm " in f.read(256)
files = list((DATA/"tiles").glob("*.city"))
assert len(files) == 18*18
for tx in range(18):
    for tz in range(18):
        lines=(DATA/"tiles"/f"{tx}_{tz}.city").read_text(encoding="utf-8").splitlines()
        x0,z0=320+tx*16,-144+tz*16
        assert lines[0]=="DESI_CITY 1" and lines[1]==f"bounds {x0} {z0} {x0+15} {z0+15}"
        traffic=False
        for line in lines[2:]:
            t=line.split()
            assert t
            if t[0]=="traffic":
                assert not traffic
                traffic=True
                continue
            COUNTS[t[0]]+=1
            if t[0]=="watercell":
                x,z=map(int,t[1:])
                assert x0<=x<x0+16 and z0<=z<z0+16
            elif t[0]=="route":
                assert traffic
                ident,width,n=int(t[1]),float(t[2]),int(t[3])
                assert ident>=0 and 2<=width<=32 and 2<=n<=10000 and len(t)==4+n*2
                assert all(math.isfinite(float(v)) for v in t[4:])
            else:
                assert not traffic and t[0] in ("road","bridge","building","park","water","crosswalk")
                x,z,w,d,h,y=map(float,t[1:])
                assert all(math.isfinite(v) for v in (x,z,w,d,h,y))
                assert x0<=math.floor(x/32)<x0+16 and z0<=math.floor(z/32)<z0+16
                assert 0<w<=10000 and 0<d<=10000 and 0<=h<=100
        assert traffic
assert COUNTS["building"]>10000 and COUNTS["road"]>10000 and COUNTS["bridge"]>100
assert COUNTS["watercell"]>1000 and COUNTS["route"]>100
assert COUNTS["crosswalk"]>100
print("Validated",len(files),"Miami tiles",dict(COUNTS))
