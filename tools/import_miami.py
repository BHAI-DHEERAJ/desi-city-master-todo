"""Create streamed Miami tiles from the BBBike OpenStreetMap XML extract.

Use --extract PATH to create a compact, reproducible source archive first.
Without --extract, rebuild tiles from the checked-in filtered archive.
"""
import argparse
from collections import defaultdict
import gzip
import hashlib
import json
import math
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "maps/osm/miami"
SOURCE = DATA / "source.osm.gz"
ORIGIN = (-80.1918, 25.7751)
SX, SZ = 111320*math.cos(math.radians(ORIGIN[1])), 111320
X0, Z0, CELLS, TILE = 320, -144, 288, 16
OX = 464*32
ROADS = {"motorway":13, "trunk":11, "primary":9, "secondary":8, "tertiary":7,
         "residential":5.5, "unclassified":5.5, "service":3.5, "motorway_link":7,
         "trunk_link":6, "primary_link":6, "secondary_link":5, "tertiary_link":5}
TAGS = {"highway", "bridge", "building", "height", "building:levels", "width",
        "natural", "leisure", "landuse", "waterway"}


def xy(lon, lat):
    return OX+(lon-ORIGIN[0])*SX, (ORIGIN[1]-lat)*SZ


def relevant(tags):
    return (tags.get("highway") in ROADS or "building" in tags or
            tags.get("natural") in ("coastline", "water") or
            tags.get("leisure") == "park" or tags.get("waterway") == "riverbank" or
            tags.get("landuse") == "reservoir")


def extract(path):
    nodes, ways, used = {}, [], set()
    opener = gzip.open if str(path).endswith(".gz") else open
    with opener(path, "rb") as stream:
        events = ET.iterparse(stream, events=("start", "end"))
        _, root = next(events)
        for event, elem in events:
            if event != "end":
                continue
            if elem.tag == "node":
                lon, lat = float(elem.get("lon")), float(elem.get("lat"))
                x, z = xy(lon, lat)
                if abs(x-OX) < 8000 and abs(z) < 8000:
                    nodes[elem.get("id")] = (lon, lat)
                root.clear()
            elif elem.tag == "way":
                tags = {t.get("k"):t.get("v") for t in elem.findall("tag") if t.get("k") in TAGS}
                if relevant(tags):
                    refs = [n.get("ref") for n in elem.findall("nd")]
                    # Preserve contiguous runs at the edge of the extract.
                    runs, run = [], []
                    for ref in refs:
                        if ref in nodes:
                            run.append(ref)
                        elif run:
                            runs.append(run); run = []
                    if run:
                        runs.append(run)
                    for part, run in enumerate(runs):
                        if len(run) < 2:
                            continue
                        if "building" in tags and len(run) != len(refs):
                            continue
                        if not any(abs(xy(*nodes[r])[0]-OX)<5000 and abs(xy(*nodes[r])[1])<5000 for r in run):
                            continue
                        way_id = elem.get("id") if len(runs)==1 and len(run)==len(refs) else str(-int(elem.get("id"))*1000-part-1)
                        ways.append((way_id, run, tags))
                        used.update(run)
                root.clear()
            elif elem.tag == "relation":
                root.clear()
    DATA.mkdir(parents=True, exist_ok=True)
    with SOURCE.open("wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0, filename="") as out:
        out.write(b'<?xml version="1.0" encoding="utf-8"?>\n<osm version="0.6" attribution="OpenStreetMap contributors" license="https://opendatacommons.org/licenses/odbl/1-0/">\n')
        for key in sorted(used, key=int):
            lon, lat = nodes[key]
            out.write(ET.tostring(ET.Element("node", id=key, lon=str(lon), lat=str(lat)), encoding="utf-8")+b"\n")
        for key, refs, tags in ways:
            way = ET.Element("way", id=key)
            for ref in refs:
                ET.SubElement(way, "nd", ref=ref)
            for k, v in sorted(tags.items()):
                ET.SubElement(way, "tag", k=k, v=v)
            out.write(ET.tostring(way, encoding="utf-8")+b"\n")
        out.write(b"</osm>\n")
    print("Filtered source", len(used), "nodes", len(ways), "ways", flush=True)
    write_provenance(path)


def write_provenance(original):
    def sha(path):
        with path.open("rb") as stream:
            return hashlib.file_digest(stream,"sha256").hexdigest()
    metadata={
        "source": "https://download.bbbike.org/osm/bbbike/Miami/Miami.osm.gz",
        "attribution": "© OpenStreetMap contributors",
        "license": "ODbL 1.0",
        "license_url": "https://opendatacommons.org/licenses/odbl/1-0/",
        "original_sha256": sha(original),
        "filtered_sha256": sha(SOURCE),
        "notes": "Filtered tags and ways. Partial ways at the extraction edge receive synthetic IDs."
    }
    (DATA/"source.json").write_text(json.dumps(metadata,indent=2)+"\n",encoding="utf-8")


def number(s, default):
    try:
        return float(str(s).strip().replace(" m", ""))
    except (ValueError, TypeError):
        return default


def tile(x, z):
    cx, cz = math.floor(x/32), math.floor(z/32)
    if X0 <= cx < X0+CELLS and Z0 <= cz < Z0+CELLS:
        return (cx-X0)//TILE, (cz-Z0)//TILE
    return None


def build():
    with gzip.open(SOURCE, "rb") as stream:
        root = ET.parse(stream).getroot()
    nodes = {n.get("id"):xy(float(n.get("lon")),float(n.get("lat"))) for n in root.findall("node")}
    features, routes, coast, water_polys = defaultdict(list), defaultdict(list), [], []
    road_cells = set()
    junctions = defaultdict(list)
    def feature(kind, x, z, w, d, h, yaw):
        key = tile(x,z)
        if key:
            features[key].append(f"{kind} {x:.3f} {z:.3f} {w:.3f} {d:.3f} {h:.3f} {yaw:.6f}")
            return True
        return False
    for way in root.findall("way"):
        tags = {t.get("k"):t.get("v") for t in way.findall("tag")}
        pts = [nodes[n.get("ref")] for n in way.findall("nd") if n.get("ref") in nodes]
        if len(pts)<2:
            continue
        if tags.get("natural") == "coastline":
            coast.extend(zip(pts,pts[1:]))
        road = tags.get("highway")
        if road in ROADS:
            width = max(2,min(32,number(tags.get("width"),ROADS[road])))
            kind = "bridge" if tags.get("bridge") not in (None,"no") else "road"
            if kind == "road" and road in ("residential", "unclassified", "tertiary", "secondary", "primary"):
                refs=[n.get("ref") for n in way.findall("nd") if n.get("ref") in nodes]
                for j,(ref,p) in enumerate(zip(refs,pts)):
                    for k in (j-1,j+1):
                        if 0<=k<len(pts):
                            dx,dz=pts[k][0]-p[0],pts[k][1]-p[1]
                            length=math.hypot(dx,dz)
                            if length>0.1:
                                junctions[ref].append((way.get("id"),width,dx/length,dz/length,length,p))
            pieces, current, current_tile = [], [], None
            for a,b in zip(pts,pts[1:]):
                length = math.dist(a,b)
                if length<0.5:
                    continue
                n = math.ceil(length/20)
                for j in range(n):
                    p = tuple(a[k]+(b[k]-a[k])*j/n for k in (0,1))
                    q = tuple(a[k]+(b[k]-a[k])*(j+1)/n for k in (0,1))
                    x,z = (p[0]+q[0])/2,(p[1]+q[1])/2
                    key = tile(x,z)
                    if key:
                        feature(kind,x,z,width,math.dist(p,q)+0.20,0,math.atan2(q[0]-p[0],q[1]-p[1]))
                        if kind == "road":
                            road_cells.add((math.floor(x/32),math.floor(z/32)))
                    if key != current_tile or not key:
                        if current:
                            pieces.append((current_tile,current))
                        current, current_tile = [], key
                    if key:
                        if not current:
                            current.append(p)
                        current.append(q)
            if current:
                pieces.append((current_tile,current))
            if ROADS[road]>=5.5 and int(way.get("id"))%3==0:
                for i,(key,part) in enumerate(pieces):
                    if len(part)<2 or sum(math.dist(a,b) for a,b in zip(part,part[1:]))<60:
                        continue
                    coords = " ".join(f"{x:.3f} {z:.3f}" for x,z in part)
                    routes[key].append(f"route {abs(int(way.get('id')))*1000+i} {width:.1f} {len(part)} {coords}")
        elif "building" in tags or tags.get("leisure")=="park" or tags.get("natural")=="water" or tags.get("waterway")=="riverbank" or tags.get("landuse")=="reservoir":
            if len(pts)<4:
                continue
            if pts[0]==pts[-1]:
                pts=pts[:-1]
            if "building" not in tags and tags.get("leisure")!="park":
                water_polys.append(pts)
                continue
            cx,cz = sum(p[0] for p in pts)/len(pts),sum(p[1] for p in pts)/len(pts)
            edges = [(pts[(i+1)%len(pts)][0]-p[0],pts[(i+1)%len(pts)][1]-p[1]) for i,p in enumerate(pts)]
            dx,dz = max(edges,key=lambda e:e[0]*e[0]+e[1]*e[1])
            yaw=math.atan2(dx,dz); c,s=math.cos(yaw),math.sin(yaw)
            local=[(c*(x-cx)-s*(z-cz),s*(x-cx)+c*(z-cz)) for x,z in pts]
            x0,x1=min(p[0] for p in local),max(p[0] for p in local)
            z0,z1=min(p[1] for p in local),max(p[1] for p in local)
            if min(x1-x0,z1-z0)<1:
                continue
            x,z=cx+c*(x0+x1)/2+s*(z0+z1)/2,cz-s*(x0+x1)/2+c*(z0+z1)/2
            h=max(2,min(100,number(tags.get("height"),number(tags.get("building:levels"),3)*3.1)))
            feature("building" if "building" in tags else "park",x,z,min(9999,x1-x0),min(9999,z1-z0),h,yaw)
    # Crosswalks at shared street nodes, excluding bridges and limited-access roads.
    crossings=set()
    for approaches in junctions.values():
        for way_id,width,dx,dz,length,p in approaches:
            others=[w for wid,w,ax,az,_,_ in approaches
                    if wid!=way_id and abs(dx*az-dz*ax)>0.65]
            if not others:
                continue
            offset=max(others)/2+2.0
            if length<offset+1.2:
                continue
            x,z=p[0]+dx*offset,p[1]+dz*offset
            key=(round(x/2),round(z/2))
            if key in crossings:
                continue
            if feature("crosswalk",x,z,width*0.80,1.8,0,math.atan2(dx,dz)):
                crossings.add(key)
    if not coast:
        raise ValueError("The extract has no coastline ways")
    # Index coastline segments and inland water polygons in 512 m bins.
    bins=defaultdict(list)
    for a,b in coast:
        steps=max(1,math.ceil(math.dist(a,b)/128))
        for i in range(steps):
            p=tuple(a[k]+(b[k]-a[k])*i/steps for k in (0,1))
            q=tuple(a[k]+(b[k]-a[k])*(i+1)/steps for k in (0,1))
            bins[math.floor((p[0]-OX)/512),math.floor(p[1]/512)].append((p,q))
    def ocean(x,z):
        bx,bz=math.floor((x-OX)/512),math.floor(z/512)
        best,side=1e30,0
        for radius in range(32):
            ring=[(bx,bz)] if not radius else (
                [(ix,iz) for ix in range(bx-radius,bx+radius+1) for iz in (bz-radius,bz+radius)]+
                [(ix,iz) for iz in range(bz-radius+1,bz+radius) for ix in (bx-radius,bx+radius)])
            for cell in ring:
                for a,b in bins.get(cell,()):
                    dx,dz=b[0]-a[0],b[1]-a[1]; den=dx*dx+dz*dz
                    if not den:
                        continue
                    t=max(0,min(1,((x-a[0])*dx+(z-a[1])*dz)/den))
                    qx,qz=x-a[0]-t*dx,z-a[1]-t*dz
                    dist=qx*qx+qz*qz
                    if dist<best:
                        best,side=dist,dx*qz-dz*qx
            if best < (max(0,radius-1)*512)**2:
                break
        return side>0
    polybins=defaultdict(list)
    for poly in water_polys:
        lo_x,hi_x=min(p[0] for p in poly),max(p[0] for p in poly)
        lo_z,hi_z=min(p[1] for p in poly),max(p[1] for p in poly)
        for ix in range(math.floor((lo_x-OX)/512),math.floor((hi_x-OX)/512)+1):
            for iz in range(math.floor(lo_z/512),math.floor(hi_z/512)+1):
                polybins[ix,iz].append(poly)
    def inside(x,z,poly):
        result=False
        for a,b in zip(poly,poly[1:]+poly[:1]):
            if (a[1]>z)!=(b[1]>z) and x < (b[0]-a[0])*(z-a[1])/(b[1]-a[1])+a[0]:
                result=not result
        return result
    water=defaultdict(list)
    for cx in range(X0,X0+CELLS):
        for cz in range(Z0,Z0+CELLS):
            x,z=(cx+0.5)*32,(cz+0.5)*32
            if (cx,cz) in road_cells:
                continue
            wet=ocean(x,z) or any(inside(x,z,p) for p in polybins.get((math.floor((x-OX)/512),math.floor(z/512)),()))
            if wet:
                key=((cx-X0)//TILE,(cz-Z0)//TILE)
                water[key].append(f"watercell {cx} {cz}")
    directory=DATA/"tiles"; directory.mkdir(parents=True,exist_ok=True)
    n=CELLS//TILE
    for tx in range(n):
        for tz in range(n):
            x0,z0=X0+tx*TILE,Z0+tz*TILE
            lines=["DESI_CITY 1",f"bounds {x0} {z0} {x0+TILE-1} {z0+TILE-1}"]
            lines+=water[tx,tz]+features[tx,tz]
            lines+=["traffic"]+routes[tx,tz]
            (directory/f"{tx}_{tz}.city").write_text("\n".join(lines)+"\n",encoding="utf-8")
    print("Wrote",n*n,"tiles,",sum(map(len,features.values())),"features,",
          sum(map(len,water.values())),"water cells,",sum(map(len,routes.values())),"routes",flush=True)


if __name__ == "__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--extract",type=Path)
    args=parser.parse_args()
    if args.extract:
        extract(args.extract)
    build()
