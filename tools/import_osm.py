"""Build streamed city features from the checked-in OSM way extract.

The output is an ODbL database derived from OpenStreetMap. Buildings use
oriented bounding boxes and roads use short segments for the prototype renderer.
"""
import argparse
import math
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]/'maps/osm/mumbai_worli'
BBOX=(72.805,19.018,72.833,19.048)
ORIGIN=(72.81670754,19.02427436)
SX,SZ=105300.0,111320.0
TAGS={'name','highway','bridge','building','height','building:levels','lanes','width',
      'natural','water','waterway','landuse','leisure','layer'}
ROADS={'motorway':13,'trunk':11,'primary':9,'secondary':8,'tertiary':7,
       'residential':5.5,'unclassified':5.5,'service':3.5,'motorway_link':7,
       'trunk_link':6,'primary_link':6,'secondary_link':5,'tertiary_link':5}


def clean(source):
    original=ET.parse(source).getroot(); root=ET.Element('osm',version='0.6',
        attribution='https://www.openstreetmap.org/copyright',license='https://opendatacommons.org/licenses/odbl/1-0/')
    ways=[]; refs=set()
    for w in original.findall('way'):
        tags={t.get('k'):t.get('v') for t in w.findall('tag')}
        if not (tags.get('highway') in ROADS or 'building' in tags or 'bridge' in tags or
                tags.get('natural') in ('coastline','water') or tags.get('leisure')=='park'):
            continue
        ways.append((w,tags)); refs.update(n.get('ref') for n in w.findall('nd'))
    for n in original.findall('node'):
        if n.get('id') in refs: ET.SubElement(root,'node',{k:n.get(k) for k in ('id','lat','lon')})
    for w,tags in ways:
        out=ET.SubElement(root,'way',id=w.get('id'))
        for n in w.findall('nd'): ET.SubElement(out,'nd',ref=n.get('ref'))
        for k,v in sorted(tags.items()):
            if k in TAGS: ET.SubElement(out,'tag',k=k,v=v)
    ROOT.mkdir(parents=True,exist_ok=True)
    ET.ElementTree(root).write(ROOT/'source.osm',encoding='utf-8',xml_declaration=True)


def xy(lon,lat): return ((lon-ORIGIN[0])*SX,(ORIGIN[1]-lat)*SZ)
def number(value,default):
    try:
        text=str(value).lower().strip().replace(' metres','').replace(' m','')
        return float(text[:-2])*0.3048 if text.endswith('ft') else float(text)
    except (TypeError,ValueError): return default


def clip(a,b,lo,hi):
    dx,dz=b[0]-a[0],b[1]-a[1]; t0,t1=0.,1.
    for p,q in ((-dx,a[0]-lo[0]),(dx,hi[0]-a[0]),(-dz,a[1]-lo[1]),(dz,hi[1]-a[1])):
        if abs(p)<1e-9:
            if q<0: return None
        else:
            t=q/p
            if p<0: t0=max(t0,t)
            else: t1=min(t1,t)
            if t0>t1: return None
    return ((a[0]+t0*dx,a[1]+t0*dz),(a[0]+t1*dx,a[1]+t1*dz))


def build():
    root=ET.parse(ROOT/'source.osm').getroot()
    nodes={n.get('id'):xy(float(n.get('lon')),float(n.get('lat'))) for n in root.findall('node')}
    lo=xy(BBOX[0],BBOX[3]); hi=xy(BBOX[2],BBOX[1]); coasts=[]; features=[]
    for w in root.findall('way'):
        tags={t.get('k'):t.get('v') for t in w.findall('tag')}
        pts=[nodes[n.get('ref')] for n in w.findall('nd') if n.get('ref') in nodes]
        if len(pts)<2: continue
        if tags.get('natural')=='coastline':
            coasts.extend(zip(pts,pts[1:])); continue
        road=tags.get('highway')
        if road in ROADS:
            width=number(tags.get('width'),ROADS[road]); width=max(2,min(32,width))
            kind='bridge' if tags.get('bridge') not in (None,'no') else 'road'
            for a,b in zip(pts,pts[1:]):
                segment=clip(a,b,lo,hi)
                if not segment: continue
                a,b=segment; dx,dz=b[0]-a[0],b[1]-a[1]; length=math.hypot(dx,dz)
                if length<0.5: continue
                n=math.ceil(length/20); yaw=math.atan2(dx,dz)
                for j in range(n):
                    t=(j+0.5)/n; x,z=a[0]+dx*t,a[1]+dz*t
                    features.append((kind,x,z,width,length/n+0.20,0,yaw))
        elif 'building' in tags or tags.get('leisure')=='park' or tags.get('natural')=='water':
            if len(pts)<4: continue
            if pts[0]==pts[-1]: pts=pts[:-1]
            cx=sum(p[0] for p in pts)/len(pts); cz=sum(p[1] for p in pts)/len(pts)
            if not (lo[0]<=cx<=hi[0] and lo[1]<=cz<=hi[1]): continue
            edges=[(pts[(i+1)%len(pts)][0]-p[0],pts[(i+1)%len(pts)][1]-p[1]) for i,p in enumerate(pts)]
            dx,dz=max(edges,key=lambda e:e[0]*e[0]+e[1]*e[1]); yaw=math.atan2(dx,dz)
            c,s=math.cos(yaw),math.sin(yaw)
            local=[(c*(x-cx)-s*(z-cz),s*(x-cx)+c*(z-cz)) for x,z in pts]
            xmin,xmax=min(p[0] for p in local),max(p[0] for p in local)
            zmin,zmax=min(p[1] for p in local),max(p[1] for p in local)
            x=cx+c*(xmin+xmax)/2+s*(zmin+zmax)/2
            z=cz-s*(xmin+xmax)/2+c*(zmin+zmax)/2
            width,depth=xmax-xmin,zmax-zmin
            if min(width,depth)<1: continue
            kind='building' if 'building' in tags else ('park' if tags.get('leisure')=='park' else 'water')
            height=number(tags.get('height'),number(tags.get('building:levels'),3)*3.1)
            features.append((kind,x,z,width,depth,max(2,min(100,height)),yaw))
    x0,z0=math.floor(lo[0]/32),math.floor(lo[1]/32); x1,z1=math.floor(hi[0]/32),math.floor(hi[1]/32)
    water=[]
    for ix in range(x0,x1+1):
        for iz in range(z0,z1+1):
            x,z=(ix+0.5)*32,(iz+0.5)*32; best=1e30; side=0
            for a,b in coasts:
                dx,dz=b[0]-a[0],b[1]-a[1]; length=dx*dx+dz*dz
                if not length: continue
                t=max(0,min(1,((x-a[0])*dx+(z-a[1])*dz)/length))
                qx,qz=x-a[0]-t*dx,z-a[1]-t*dz; dist=qx*qx+qz*qz
                if dist<best: best=dist; side=dx*qz-dz*qx
            if side>0: water.append((ix,iz))
    lines=['DESI_CITY 1',f'bounds {x0} {z0} {x1} {z1}']
    lines.extend(f'watercell {x} {z}' for x,z in water)
    lines.extend(f'{k} {x:.3f} {z:.3f} {w:.3f} {d:.3f} {h:.3f} {yaw:.6f}' for k,x,z,w,d,h,yaw in features)
    (ROOT/'city.features').write_text('\n'.join(lines)+'\n',encoding='utf-8')
    print(len(features),'features',len(water),'water cells','bounds',x0,z0,x1,z1)


if __name__=='__main__':
    p=argparse.ArgumentParser(); p.add_argument('--clean-from',type=Path); args=p.parse_args()
    if args.clean_from: clean(args.clean_from)
    build()
