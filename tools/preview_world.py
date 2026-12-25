"""Render offline map and 3D asset previews. Requires Pillow.

These are illustrations of the checked-in geometry, not device screenshots.
Run python tools/preview_world.py to refresh docs/previews/.
"""
from array import array
import math
from pathlib import Path
import struct
from PIL import Image, ImageDraw, ImageFont

ROOT=Path(__file__).resolve().parents[1]
DATA=ROOT/"maps/osm/miami/tiles"
OUT=ROOT/"docs/previews"
OUT.mkdir(parents=True,exist_ok=True)
INK=(225,235,241)
MUTED=(150,170,185)
BG=(16,25,35)
ACCENT=(89,218,186)

def font(size, bold=False):
    names=["C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf",
           "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"]
    for name in names:
        try: return ImageFont.truetype(name,size)
        except OSError: pass
    return ImageFont.load_default(size=size)

def read():
    features=[]; water=[]
    for path in sorted(DATA.glob("*.city")):
        for line in path.read_text(encoding="utf-8").splitlines()[2:]:
            t=line.split()
            if t[0]=="watercell":
                water.append(tuple(map(int,t[1:])))
            elif t[0] in ("road","bridge","building","park","water"):
                features.append((t[0],*map(float,t[1:])))
    return features,water

def corners(x,z,w,d,yaw):
    c,s=math.cos(yaw),math.sin(yaw)
    return [(x+c*u+s*v,z-s*u+c*v) for u,v in
            ((-w/2,-d/2),(w/2,-d/2),(w/2,d/2),(-w/2,d/2))]

def overview(features,water):
    im=Image.new("RGB",(1460,1120),BG); draw=ImageDraw.Draw(im)
    draw.text((30,20),"MIAMI  /  STREAMED WORLD",font=font(32,True),fill=INK)
    draw.text((31,64),"OpenStreetMap geometry  •  north up  •  9.2 km × 9.2 km bounds",font=font(18),fill=MUTED)
    left,top,side=30,110,980
    x0,z0=320*32,-144*32; extent=288*32; scale=side/extent
    layer=Image.new("RGB",(side,side),(190,181,158)); md=ImageDraw.Draw(layer)
    def p(x,z): return ((x-x0)*scale,(z-z0)*scale)
    for x,z in water:
        a,b=p(x*32,z*32); c,d=p((x+1)*32,(z+1)*32)
        md.rectangle((a,b,c,d),fill=(61,133,160))
    colors={"park":(107,151,100),"water":(61,133,160),"road":(242,227,197),
            "bridge":(246,186,94),"building":(128,119,105)}
    for kind in ("water","park","road","bridge","building"):
        for k,x,z,w,d,h,y in features:
            if k!=kind: continue
            md.polygon([p(a,b) for a,b in corners(x,z,w,d,y)],fill=colors[k])
    for i in range(1,18):
        v=side*i/18
        md.line((v,0,v,side),fill=(151,164,158),width=1)
        md.line((0,v,side,v),fill=(151,164,158),width=1)
    sx,sy=p(14845.721,-8.053)
    md.ellipse((sx-7,sy-7,sx+7,sy+7),fill=ACCENT,outline=BG,width=2)
    im.paste(layer,(left,top))
    draw.rectangle((left,top,left+side,top+side),outline=(98,118,126),width=2)
    x=1040
    draw.text((x,115),"Map layers",font=font(24,True),fill=INK)
    for i,(k,label) in enumerate((("building","Buildings"),("road","Roads"),("bridge","Bridges"),
                                  ("park","Parks"),("water","Water"))):
        y=165+i*39
        draw.rounded_rectangle((x,y,x+24,y+22),radius=4,fill=colors[k])
        draw.text((x+36,y-2),label,font=font(19),fill=INK)
    draw.ellipse((x,366,x+22,388),fill=ACCENT)
    draw.text((x+36,365),"Travel spawn",font=font(19),fill=INK)
    draw.text((x,425),"Streamed assets",font=font(23,True),fill=INK)
    for i,line in enumerate(("324 map tiles","31,477 buildings","92,441 road segments",
                             "3,081 bridge segments","1,351 traffic routes")):
        draw.text((x,466+i*32),line,font=font(18),fill=MUTED)
    draw.text((x,655),"Map limitations",font=font(23,True),fill=INK)
    for i,line in enumerate(("Water uses 32 m cells.","Buildings use bounding","footprints and estimated",
                             "heights. Interior layouts","are shared.")):
        draw.text((x,699+i*27),line,font=font(18),fill=MUTED)
    draw.text((1040,905),"Source",font=font(23,True),fill=INK)
    draw.text((1040,940),"© OpenStreetMap contributors",font=font(16),fill=MUTED)
    draw.text((1040,967),"BBBike extract · ODbL 1.0",font=font(16),fill=MUTED)
    im.save(OUT/"miami-overview.png")

def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def mul(a,k): return tuple(x*k for x in a)
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):
    n=math.sqrt(dot(a,a))
    return mul(a,1/n) if n>1e-8 else (0,0,0)
def shade(color,n):
    k=.48+.52*max(0,dot(unit(n),unit((.45,.85,.30))))
    return tuple(max(0,min(255,round(v*k))) for v in color)

def street(features,water):
    im=Image.new("RGB",(1400,900),BG); draw=ImageDraw.Draw(im)
    draw.rectangle((0,88,1400,835),fill=(174,194,200))
    focus=(14826.696,0,-142.52); cam=unit((.60,.80,1.0))
    forward=mul(cam,-1); right=unit(cross(forward,(0,1,0))); up=cross(right,forward)
    scale=12
    def project(p):
        q=sub(p,focus)
        depth=dot(q,cam)
        perspective=110/max(20,110-depth)
        return (700+dot(q,right)*scale*perspective,490-dot(q,up)*scale*perspective,depth)
    ground=[]; surface=[]; solids=[]
    def poly(points,color,layer,normal=None):
        proj=[project(p) for p in points]
        if any(p[2]>90 for p in proj): return
        if normal is None and len(points)>=3: normal=cross(sub(points[1],points[0]),sub(points[2],points[0]))
        layer.append((sum(p[2] for p in proj)/len(proj),[(p[0],p[1]) for p in proj],shade(color,normal)))
    def flat(x,z,w,d,y,yaw,color,layer):
        pts=[(a,y,b) for a,b in corners(x,z,w,d,yaw)]
        poly(pts,color,layer,(0,1,0))
    def box(x,z,w,d,h,yaw,color):
        cs=corners(x,z,w,d,yaw)
        bottom=[(a,0,b) for a,b in cs]; top=[(a,h,b) for a,b in cs]
        poly(top,color,solids,(0,1,0))
        for i in range(4):
            j=(i+1)%4
            pts=[bottom[i],bottom[j],top[j],top[i]]
            n=unit(cross(sub(pts[1],pts[0]),sub(pts[2],pts[0])))
            mid=mul(add(bottom[i],bottom[j]),.5)
            if dot(n,(mid[0]-x,0,mid[2]-z))<0: n=mul(n,-1)
            poly(pts,color,solids,n)
            floors=min(18,max(1,int(h/3)))
            cols=min(12,max(1,int(math.dist(cs[i],cs[j])/2.5)))
            edge=sub(bottom[j],bottom[i])
            for row in range(floors):
                for col in range(cols):
                    a=(col+.18)/cols; b=(col+.82)/cols
                    p=add(add(bottom[i],mul(edge,a)),mul(n,.018))
                    q=add(add(bottom[i],mul(edge,b)),mul(n,.018))
                    lo,hi=(row+.22)*h/floors,(row+.78)*h/floors
                    poly([add(p,(0,lo,0)),add(q,(0,lo,0)),add(q,(0,hi,0)),add(p,(0,hi,0))],
                         (72,104,116),solids,n)
    wet=set(water); cx,cz=math.floor(focus[0]/32),math.floor(focus[2]/32)
    for x in range(cx-5,cx+6):
        for z in range(cz-5,cz+6):
            flat((x+.5)*32,(z+.5)*32,32,32,-.24,0,
                 (65,139,166) if (x,z) in wet else (177,170,148),ground)
    for kind,x,z,w,d,h,y in features:
        if math.hypot(x-focus[0],z-focus[2])>100: continue
        if kind in ("road","bridge","park","water"):
            col={"road":(68,73,77),"bridge":(87,91,92),"park":(105,146,95),"water":(63,136,163)}[kind]
            flat(x,z,w,d,.02 if kind in ("road","bridge") else .0,y,col,surface)
            if kind=="bridge" and math.hypot(x-focus[0],z-focus[2])<55:
                c,s=math.cos(y),math.sin(y)
                for side in (-1,1):
                    rx=x+c*side*(w/2-.12); rz=z-s*side*(w/2-.12)
                    flat(rx,rz,.20,d,.85,y,(165,164,152),solids)
        elif kind=="building":
            # Cut away foreground buildings that would conceal the staged street.
            horizontal=unit((cam[0],0,cam[2]))
            delta=(x-focus[0],0,z-focus[2])
            along=dot(delta,horizontal)
            lateral=math.sqrt(max(0,dot(delta,delta)-along*along))
            if along>0 and lateral<math.hypot(w,d)/2+9:
                continue
            palette=((199,179,147),(174,187,185),(194,160,139),(165,178,191))
            box(x,z,w,d,h,y,palette[int(abs(x*3+z*7))%4])
    def mesh(path,position,size,yaw,texture=None,tint=(1,1,1)):
        data=path.read_bytes(); magic,nv,ni=struct.unpack_from("<4sII",data)
        assert magic==b"DNC1"
        verts=list(struct.iter_unpack("<13f",data[12:12+nv*52]))
        inds=array("I"); inds.frombytes(data[12+nv*52:])
        tex=Image.open(texture).convert("RGB") if texture else None
        c,s=math.cos(yaw),math.sin(yaw)
        def transform(v):
            x,y,z=v[0]*size[0],v[1]*size[1],v[2]*size[2]
            return add(position,(c*x+s*z,y,-s*x+c*z))
        for i in range(0,len(inds),3):
            v=[verts[inds[i+j]] for j in range(3)]
            pts=[transform(a) for a in v]
            n=cross(sub(pts[1],pts[0]),sub(pts[2],pts[0]))
            col=tuple(sum(a[8+k] for a in v)/3*255 for k in range(3))
            if tex:
                u=sum(a[6] for a in v)/3%1; vv=sum(a[7] for a in v)/3%1
                col=tex.getpixel((min(tex.width-1,int(u*tex.width)),min(tex.height-1,int((1-vv)*tex.height))))
            col=tuple(max(0,min(255,round(col[k]*tint[k]))) for k in range(3))
            poly(pts,col,solids,n)
    # Staged examples use the same packed models as the game.
    mesh(ROOT/"models/imported/bmw/model.bin", (14826.696,.74,-142.52), (2,1.48,4.4),.025,tint=(.55,.72,1))
    for name,x,z in (("realistic-man",14832,-138),("realistic-woman",14832,-145)):
        base=ROOT/"models/crowd"/name
        mesh(base/"far.bin",(x,1.025,z),(.94,1.91,.52),.3,base/"color.ppm")
    for layer in (ground,surface,solids):
        for _,points,color in sorted(layer,key=lambda p:p[0]):
            draw.polygon(points,fill=color)
    draw.rectangle((0,0,1400,88),fill=BG)
    draw.text((28,15),"MIAMI  /  3D GEOMETRY PREVIEW",font=font(30,True),fill=INK)
    draw.text((29,56),"Downtown street · offline illustration using map features and packed game models",font=font(18),fill=MUTED)
    draw.rectangle((0,835,1400,900),fill=BG)
    draw.text((29,848),"Staged actors · foreground cutaway · approximate lighting · not a device screenshot",
              font=font(18),fill=MUTED)
    draw.text((29,873),"© OpenStreetMap contributors",font=font(15),fill=MUTED)
    im.save(OUT/"miami-street.png")

def status():
    im=Image.new("RGB",(1200,780),BG); d=ImageDraw.Draw(im)
    d.text((30,22),"DESI CITY  /  FEATURE STATUS",font=font(32,True),fill=INK)
    d.text((30,68),"Current prototype scope · roadmap items remain in MASTER_TODO.md",font=font(18),fill=MUTED)
    groups=[
        ("IMPLEMENTED",(81,196,155),["Streamed Mumbai and Miami maps","Vehicle entry, driving and saved positions",
         "Walking, sprinting and jumping","Day and night lighting, periodic rain","NPCs, traffic and conversations"]),
        ("PROTOTYPE",(232,180,88),["Water and building shapes are approximate","Shared interiors and one repeatable job",
         "Simple traffic routes and police citations","Limited vehicle model selection","Adaptive resolution needs device testing"]),
        ("PLANNED",(139,159,184),["Unique interiors and more businesses","Road-following navigation and phone apps",
         "NPC schedules and richer missions","More vehicle models and garages","Device profiling and release testing"])]
    for i,(title,color,items) in enumerate(groups):
        x=30+i*390
        d.rounded_rectangle((x,125,x+370,720),radius=15,fill=(25,37,50),outline=(50,68,83),width=2)
        d.rectangle((x+16,148,x+20,189),fill=color)
        d.text((x+30,149),title,font=font(23,True),fill=color)
        for j,item in enumerate(items):
            y=210+j*95
            d.ellipse((x+22,y+7,x+30,y+15),fill=color)
            words=item.split(); lines=[]; line=""
            for word in words:
                test=(line+" "+word).strip()
                if d.textlength(test,font=font(18))>310 and line:
                    lines.append(line); line=word
                else: line=test
            if line: lines.append(line)
            for k,line in enumerate(lines): d.text((x+40,y+k*25),line,font=font(18),fill=INK)
    im.save(OUT/"feature-status.png")

def model_gallery():
    im=Image.new("RGB",(1320,900),BG); d=ImageDraw.Draw(im)
    d.text((28,20),"DESI CITY  /  MODEL GALLERY",font=font(32,True),fill=INK)
    d.text((29,65),"Packed game meshes · offline preview · approximate lighting",font=font(18),fill=MUTED)
    entries=[
        ("BMW starter","models/imported/bmw/model.bin",(2,1.48,4.4),None),
        ("Hatchback","models/imported/hatchback/model.bin",(2.183,1.921,4.2),"models/imported/hatchback/color.ppm"),
        ("Motorcycle","models/imported/motorcycle/model.bin",(.706,1.107,2.1),"models/imported/motorcycle/color.ppm"),
        ("Civilian","models/crowd/realistic-man/far.bin",(.94,1.91,.52),"models/crowd/realistic-man/color.ppm"),
        ("Civilian","models/crowd/realistic-woman/far.bin",(.94,1.91,.52),"models/crowd/realistic-woman/color.ppm"),
        ("Range Rover","models/imported/range_rover/model.bin",(1.631,1.887,4.2),"models/imported/range_rover/color.ppm")]
    cam=unit((.85,.55,-1)); right=unit(cross((0,1,0),cam)); up=cross(cam,right)
    for j,(label,filename,size,texture) in enumerate(entries):
        x=28+(j%3)*430; y=105+(j//3)*385
        d.rounded_rectangle((x,y,x+410,y+365),radius=14,fill=(25,37,50),outline=(50,68,83),width=2)
        raw=(ROOT/filename).read_bytes(); _,nv,ni=struct.unpack_from("<4sII",raw)
        verts=list(struct.iter_unpack("<13f",raw[12:12+nv*52]))
        indices=array("I"); indices.frombytes(raw[12+nv*52:])
        tex=Image.open(ROOT/texture).convert("RGB") if texture else None
        pts=[(v[0]*size[0],v[1]*size[1],v[2]*size[2]) for v in verts]
        pr=[(dot(p,right),-dot(p,up),dot(p,cam)) for p in pts]
        minx,maxx=min(p[0] for p in pr),max(p[0] for p in pr)
        miny,maxy=min(p[1] for p in pr),max(p[1] for p in pr)
        scale=min(365/max(1e-5,maxx-minx),270/max(1e-5,maxy-miny))
        mx,my=(minx+maxx)/2,(miny+maxy)/2
        polygons=[]
        for k in range(0,ni,3):
            ids=indices[k:k+3]; v=[verts[i] for i in ids]
            normal=unit(tuple(sum(a[3+c]/size[c] for a in v) for c in range(3)))
            if dot(normal,cam)<0: continue
            col=tuple(sum(a[8+c] for a in v)*85 for c in range(3))
            if tex:
                u=sum(a[6] for a in v)/3%1; vv=sum(a[7] for a in v)/3%1
                col=tex.getpixel((min(tex.width-1,int(u*tex.width)),min(tex.height-1,int((1-vv)*tex.height))))
            points=[(x+205+(pr[i][0]-mx)*scale,y+155+(pr[i][1]-my)*scale) for i in ids]
            polygons.append((sum(pr[i][2] for i in ids)/3,points,shade(col,normal)))
        for _,points,col in sorted(polygons,key=lambda a:a[0]): d.polygon(points,fill=col)
        d.text((x+18,y+319),label,font=font(22,True),fill=INK)
    im.save(OUT/"model-gallery.png")

if __name__=="__main__":
    features,water=read()
    overview(features,water)
    street(features,water)
    status()
    model_gallery()
    print("Wrote previews to",OUT)
