"""Build original colored OBJ models using only the Python standard library."""
import argparse
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def model_path(name):
    if name == "player":
        return Path("characters/player/player.obj")
    if name.startswith("npc_"):
        folder = name.removesuffix("_low")
        return Path("characters/npcs") / folder / (name + ".obj")
    if name.startswith("car_"):
        return Path("vehicles") / name / (name + ".obj")
    if name.startswith("house_"):
        return Path("buildings") / name / (name + ".obj")
    return Path("environment") / name / (name + ".obj")


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def unit(a):
    length = math.sqrt(sum(x*x for x in a))
    return tuple(x/length for x in a) if length else (0, 1, 0)


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def rgb(hexcode):
    return tuple(int(hexcode[i:i+2], 16)/255 for i in (0, 2, 4))


class Model:
    def __init__(self, low_detail=False):
        self.faces = []
        self.joint = 0
        self.low_detail = low_detail

    def face(self, points, color, normals=None, outward=None):
        normal = unit(cross(sub(points[1], points[0]), sub(points[2], points[0])))
        if outward and dot(normal, outward) < 0:
            points = list(reversed(points))
            if normals:
                normals = list(reversed(normals))
            normal = tuple(-v for v in normal)
        self.faces.append((points, rgb(color), normals or [normal]*len(points), self.joint))

    def box(self, center, size, color):
        x, y, z = center
        a, b, c = (v/2 for v in size)
        for n, u, v in [
            ((1,0,0),(0,0,-c),(0,b,0)), ((-1,0,0),(0,0,c),(0,b,0)),
            ((0,1,0),(a,0,0),(0,0,-c)), ((0,-1,0),(a,0,0),(0,0,c)),
            ((0,0,1),(a,0,0),(0,b,0)), ((0,0,-1),(-a,0,0),(0,b,0))]:
            mid = (x+n[0]*a, y+n[1]*b, z+n[2]*c)
            points = [tuple(mid[j]+s*u[j]+t*v[j] for j in range(3))
                      for s,t in ((-1,-1),(1,-1),(1,1),(-1,1))]
            self.face(points, color, outward=n)

    def ellipsoid(self, center, radii, color, sides=12, rings=8, low=-math.pi/2, high=math.pi/2):
        if self.low_detail:
            sides, rings = min(sides,6), min(rings,3)
        def point(i, j):
            lat = low+(high-low)*j/rings
            lon = 2*math.pi*(i % sides)/sides
            d = (math.cos(lat)*math.cos(lon), math.sin(lat), math.cos(lat)*math.sin(lon))
            p = tuple(center[k]+d[k]*radii[k] for k in range(3))
            n = unit(tuple(d[k]/radii[k] for k in range(3)))
            return p, n
        for j in range(rings):
            for i in range(sides):
                corners = [point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)]
                points, normals = zip(*corners)
                self.face(list(points),color,list(normals),unit(tuple(sum(n[k] for n in normals) for k in range(3))))

    def wheel(self, x, y, z, radius, width):
        count = 14
        for i in range(count):
            a, b = 2*math.pi*i/count, 2*math.pi*(i+1)/count
            ring = [(y+radius*math.cos(t), z+radius*math.sin(t)) for t in (a,b)]
            points = [(x-width/2,*ring[0]),(x+width/2,*ring[0]),
                      (x+width/2,*ring[1]),(x-width/2,*ring[1])]
            self.face(points,"242931",outward=(0,math.cos((a+b)/2),math.sin((a+b)/2)))
        for side in (-1,1):
            for r, col, offset in ((radius,"242931",0),(radius*0.57,"aab1b8",0.006),(radius*0.23,"525c64",0.012)):
                xx=x+side*(width/2+offset)
                pts=[(xx,y+r*math.cos(2*math.pi*i/count),z+r*math.sin(2*math.pi*i/count)) for i in range(count)]
                self.face(pts,col,outward=(side,0,0))
            for i in range(5):
                a=2*math.pi*i/5
                xx=x+side*(width/2+0.016)
                pts=[(xx,y+radius*r*math.cos(a+t),z+radius*r*math.sin(a+t))
                     for r,t in ((0.18,-0.25),(0.54,-0.12),(0.54,0.12),(0.18,0.25))]
                self.face(pts,"c5c7c7",outward=(side,0,0))

    def body_loft(self, sections, color):
        rings=[]
        for z,w,lo,hi in sections:
            bevel=min(0.12,(hi-lo)*0.28)
            rings.append([(x,y,z) for x,y in [
                (-w+bevel,lo),(w-bevel,lo),(w,lo+bevel),(w,hi-bevel),
                (w-bevel,hi),(-w+bevel,hi),(-w,hi-bevel),(-w,lo+bevel)]])
        for i in range(len(rings)-1):
            mid=(sections[i][2]+sections[i][3]+sections[i+1][2]+sections[i+1][3])/4
            for j in range(8):
                k=(j+1)%8
                pts=[rings[i][j],rings[i][k],rings[i+1][k],rings[i+1][j]]
                out=(sum(p[0] for p in pts)/4,sum(p[1] for p in pts)/4-mid,0)
                self.face(pts,color,outward=out)
        self.face(rings[0],color,outward=(0,0,-1))
        self.face(rings[-1],color,outward=(0,0,1))

    def write(self, name, dimensions):
        w,h,d = dimensions
        vertices, faces, lookup = [], [], {}
        materials = {}
        for points, color, normals, joint in self.faces:
            indices = []
            for p,n in zip(points,normals):
                pos = (p[0]/w, (p[1]-h/2)/h, p[2]/d)
                norm = unit((n[0]*w,n[1]*h,n[2]*d))
                key = tuple(round(v,6) for v in (*pos,*color,*norm,joint))
                if key not in lookup:
                    vertices.append(key)
                    lookup[key] = len(vertices)
                indices.append(lookup[key])
            material = "mat_" + "".join(f"{round(c*255):02x}" for c in color)
            materials[material] = color
            faces.append((indices,material))
        lines = ["# Original DESI CITY model. Vertex colors and joint IDs follow XYZ.",
                 f"mtllib {name}.mtl"]
        for v in vertices:
            lines.append("v " + " ".join(f"{x:.6f}" for x in v[:6]))
            if v[9]:
                lines.append(f"# joint {int(v[9])}")
        for v in vertices:
            lines.append("vn " + " ".join(f"{x:.6f}" for x in v[6:9]))
        previous = None
        for face,material in faces:
            if material != previous:
                lines.append("usemtl " + material)
                previous = material
            lines.append("f " + " ".join(f"{k}//{k}" for k in face))
        mtl = ["# Original DESI CITY materials"]
        for material,color in materials.items():
            mtl.extend(["newmtl "+material, "Kd "+" ".join(f"{c:.6f}" for c in color),
                        "Ka 0.15 0.15 0.15", "Ks 0.12 0.12 0.12", "Ns 24", ""])
        return (("\n".join(lines)+"\n").encode("ascii"),
                ("\n".join(mtl).rstrip()+"\n").encode("ascii"))


def person(name, skin, shirt, pants, hair, style, low_detail=False):
    m = Model(low_detail)
    for x in (-0.13,0.13):
        m.joint = 1 if x < 0 else 2
        m.ellipsoid((x,0.55,0),(0.105,0.43,0.115),pants,10,6)
        m.box((x,0.12,-0.075),(0.19,0.17,0.39),"34343a")
        m.box((x,0.045,-0.075),(0.20,0.06,0.40),"d3c5ad")
        if not low_detail:
            m.ellipsoid((x,0.16,-0.12),(0.09,0.075,0.16),"41434a",12,6)
            for z in (-0.22,-0.18,-0.14):
                m.box((x,0.222,z),(0.115,0.012,0.018),"b7b5aa")
            m.box((x,0.22,0.02),(0.17,0.045,0.17),pants)
    m.joint = 0
    m.ellipsoid((0,1.13,0),(0.29,0.37,0.17),shirt,18,10)
    if style in (0,2):
        m.box((0,0.91,0),(0.47,0.28,0.28),shirt)
    if not low_detail:
        m.box((0,1.28,-0.158),(0.045,0.30,0.025),shirt)
        for y in (1.18,1.26,1.34):
            m.ellipsoid((0,y,-0.178),(0.018,0.018,0.012),"d6c7a8",8,4)
        for x in (-0.085,0.085):
            m.ellipsoid((x,1.43,-0.095),(0.085,0.055,0.065),shirt,10,5)
    for x in (-0.34,0.34):
        m.joint = 3 if x < 0 else 4
        m.ellipsoid((x,1.30,0),(0.11,0.18,0.12),shirt,10,6)
        m.ellipsoid((x*1.08,1.10,0),(0.079,0.17,0.082),skin,10,6)
        m.ellipsoid((x*1.11,0.94,-0.015),(0.077,0.10,0.074),skin,10,6)
        if not low_detail:
            for dz in (-0.05,-0.018,0.014,0.044):
                m.ellipsoid((x*1.11,0.875,dz-0.015),(0.026,0.058,0.019),skin,8,5)
            m.ellipsoid((x*1.02,0.93,-0.065),(0.038,0.061,0.035),skin,8,5)
    m.joint = 0
    m.ellipsoid((0,1.49,0),(0.10,0.12,0.10),skin,10,5)
    m.ellipsoid((0,1.68,-0.015),(0.155,0.205,0.16),skin,24,14)
    m.ellipsoid((0,1.68,-0.175),(0.039,0.063,0.052),skin,12,8)
    for x in (-0.064,0.064):
        m.ellipsoid((x,1.715,-0.158),(0.036,0.017,0.016),"d0c6b5",10,5)
        m.ellipsoid((x,1.715,-0.173),(0.014,0.015,0.009),"302821",10,5)
        if not low_detail:
            m.ellipsoid((x,1.746,-0.154),(0.043,0.012,0.015),hair,10,5)
    if not low_detail:
        for x in (-0.155,0.155):
            m.ellipsoid((x,1.68,0),(0.033,0.067,0.04),skin,12,7)
        m.ellipsoid((0,1.609,-0.157),(0.054,0.012,0.014),"925a50",12,5)
        m.ellipsoid((0,1.72,0.087),(0.145,0.14,0.09),hair,16,8)
    m.ellipsoid((0,1.75,0.005),(0.163,0.155,0.17),hair,20,8,0,math.pi/2)
    if style == 1:
        m.ellipsoid((0,1.66,0.15),(0.12,0.13,0.12),hair)
    if style == 2:
        m.ellipsoid((0,1.53,0.15),(0.13,0.22,0.10),hair)
        m.face([(-0.24,1.43,-0.12),(-0.15,1.46,-0.15),(0.25,0.88,-0.13),(0.15,0.86,-0.15)],
               "e4a44c",outward=(0,0,-1))
        m.face([(0.15,0.86,-0.15),(0.25,0.88,-0.13),(0.28,0.69,-0.12),(0.17,0.68,-0.14)],
               "e4a44c",outward=(0,0,-1))
    if style == 3:
        m.box((0,1.20,0.18),(0.36,0.42,0.17),"495a4c")
        for x in (-0.20,0.20):
            m.box((x,1.27,-0.12),(0.055,0.35,0.055),"495a4c")
    if not low_detail and (name=="player" or style==4):
        m.ellipsoid((0,1.635,-0.145),(0.076,0.017,0.022),hair,14,5)
    if not low_detail and style==4:
        for x in (-0.067,0.067):
            m.ellipsoid((x,1.718,-0.176),(0.053,0.032,0.012),"756e5f",12,5)
            m.ellipsoid((x,1.718,-0.184),(0.043,0.024,0.008),"81928f",12,5)
    if not low_detail and name=="player":
        m.ellipsoid((0,1.83,-0.04),(0.14,0.07,0.13),hair,16,6)
        m.box((-0.17,1.30,-0.145),(0.14,0.11,0.025),shirt)
        m.box((-0.17,1.35,-0.16),(0.15,0.025,0.025),"23575d")
    return m.write(name,(0.94,1.91,0.52))


def car(name, body, roof, variant):
    m = Model()
    glass, trim = "486878", "303943"
    m.body_loft([(-1.96,0.75,0.38,0.66),(-1.70,0.88,0.34,0.78),
                 (-0.85,0.89,0.33,0.83),(0.85,0.89,0.33,0.83),
                 (1.70,0.87,0.36,0.78),(1.96,0.75,0.40,0.68)],body)
    m.box((0,0.36,0),(1.72,0.14,3.70),trim)
    m.box((0,0.78,-1.36),(1.69,0.18,1.18),body)
    m.box((0,0.77,1.53),(1.67,0.16,0.85),body)
    zfront=-0.93 if variant != 1 else -1.10
    zback=1.10 if variant != 2 else 1.45
    bottom=[(-0.79,0.81,zfront),(0.79,0.81,zfront),(0.79,0.81,zback),(-0.79,0.81,zback)]
    top=[(-0.66,1.43,zfront+0.42),(0.66,1.43,zfront+0.42),
         (0.66,1.43,zback-0.31),(-0.66,1.43,zback-0.31)]
    for i in range(4):
        j=(i+1)%4
        out=((bottom[i][0]+bottom[j][0])/2,0,(bottom[i][2]+bottom[j][2])/2)
        m.face([bottom[i],bottom[j],top[j],top[i]],glass,outward=out)
    m.face(top,roof,outward=(0,1,0))
    if variant == 2:
        for x in (-0.54,0.54):
            m.box((x,1.51,0.12),(0.08,0.10,1.72),"525b60")
    if variant == 1:
        m.box((0,0.88,1.78),(1.55,0.055,0.27),roof)
    for side in (-1,1):
        m.box((side*0.785,1.06,0.15),(0.055,0.45,0.075),roof)
        m.box((side*0.90,0.79,0.25),(0.035,0.05,0.25),"bfc1bd")
        m.box((side*0.895,0.51,0),(0.025,0.035,2.1),trim)
        for z in (-0.55,0.65):
            m.box((side*0.90,0.64,z),(0.02,0.28,0.018),trim)
        m.box((side*0.96,0.95,zfront+0.2),(0.22,0.12,0.18),body)
        for z in (-1.24,1.24):
            m.wheel(side*0.84,0.34,z,0.33,0.20)
        m.box((side*0.58,0.64,-1.97),(0.42,0.17,0.035),"f3df9c")
        m.box((side*0.61,0.63,1.97),(0.37,0.15,0.035),"b74837")
    m.box((0,0.48,-1.98),(0.62,0.15,0.04),trim)
    for x in (-0.22,-0.11,0,0.11,0.22):
        m.box((x,0.49,-2.005),(0.025,0.10,0.015),"92999b")
    return m.write(name,(2.15,1.48,4.0))


def house(name, wall, roof, accent, variant):
    m = Model()
    m.box((0,0.12,0),(8.8,0.24,7.7),"a4a19a")
    m.box((0,2.1,0.15),(8.2,3.9,6.6),wall)
    if variant == 1:
        m.box((0,4.12,0.15),(8.9,0.25,7.4),roof)
        for x in (-4.26,4.26):
            m.box((x,4.45,0.15),(0.20,0.55,7.2),wall)
        for z in (-3.35,3.65):
            m.box((0,4.45,z),(8.5,0.55,0.20),wall)
    else:
        # Pitched roof, eaves and ridge.
        a,b,c,d=(-4.55,4.05,-3.65),(4.55,4.05,-3.65),(4.55,4.05,3.95),(-4.55,4.05,3.95)
        e,f=(-4.55,5.10,0.15),(4.55,5.10,0.15)
        m.face([a,b,f,e],roof,outward=(0,1,-1))
        m.face([d,c,f,e],roof,outward=(0,1,1))
        m.face([a,e,d],wall,outward=(-1,0,0))
        m.face([b,c,f],wall,outward=(1,0,0))
    m.box((0,0.13,-3.7),(3.1,0.25,1.4),"aaa698")
    m.box((0,1.30,-3.19),(1.17,2.38,0.12),accent)
    m.box((0.39,1.25,-3.28),(0.10,0.10,0.10),"d2b36b")
    for x in (-2.7,2.7):
        m.box((x,2.10,-3.20),(1.70,1.40,0.13),accent)
        m.box((x,2.10,-3.28),(1.43,1.12,0.06),"527485")
        m.box((x,2.10,-3.33),(0.07,1.18,0.06),accent)
    for side in (-1,1):
        for z in (-1.5,1.4):
            m.box((side*4.12,2.1,z),(0.12,1.35,1.65),accent)
            m.box((side*4.19,2.1,z),(0.06,1.10,1.39),"527485")
            m.box((side*4.23,2.1,z),(0.06,1.15,0.06),accent)
            m.box((side*4.23,1.40,z),(0.28,0.13,1.85),roof)
    for x in (-2.7,2.7):
        m.box((x,2.1,-3.34),(1.45,0.06,0.07),accent)
        m.box((x,1.38,-3.30),(1.85,0.14,0.32),roof)
        m.box((x,2.91,-3.29),(1.95,0.12,0.38),wall)
    m.box((0,2.96,-3.25),(1.5,0.20,0.20),accent)
    m.box((0,0.38,-3.31),(1.45,0.12,0.25),roof)
    if variant != 1:
        m.box((0,2.95,-3.72),(3.1,0.15,1.2),roof)
        for x in (-1.4,1.4):
            m.box((x,1.53,-4.12),(0.13,2.85,0.13),accent)
    if variant == 2:
        m.box((0,3.17,-3.74),(4.3,0.14,1.25),roof)
        m.box((0,3.60,-4.28),(4.3,0.08,0.08),accent)
        for i in range(9):
            m.box((-2+i*0.5,3.42,-4.28),(0.06,0.40,0.06),accent)
    return m.write(name,(9.2,5.15,8.5))


def tree():
    m=Model()
    m.box((0,1.2,0),(0.30,2.4,0.30),"79573d")
    for x,y,z,r,col in [(0,3.15,0,1.28,"668c43"),(-0.75,2.9,0.15,0.85,"769c4b"),
                         (0.7,3.0,0.3,0.85,"587f3e"),(0,3.6,-0.4,0.95,"82a650")]:
        m.ellipsoid((x,y,z),(r,r*0.85,r),col,9,5)
    return m.write("tree",(3.4,4.5,3.4))


def generate():
    result={}
    people=[
        ("player","a96e4c","287b83","34415a","292325",0),
        ("npc_a","bd835d","c97742","545b65","30251f",1),
        ("npc_b","966344","af5360","39465d","292329",2),
        ("npc_c","c58d68","637d9c","665449","3b2e25",3),
        ("npc_d","ad7451","d1ae65","48584e","79726b",4)]
    for args in people:
        result[args[0]]=person(*args)
        if args[0].startswith("npc_"):
            result[args[0]+"_low"]=person(*args,low_detail=True)
    for i,(name,body,roof) in enumerate([
        ("car_a","c17a39","d99a58"),("car_b","407a91","497184"),("car_c","a8a9a1","c6c6bd")]):
        result[name]=car(name,body,roof,i)
    for i,(name,wall,roof,accent) in enumerate([
        ("house_a","d5b27c","a65740","6d4d3a"),("house_b","a6c2bc","667b80","466067"),
        ("house_c","d2a18c","875b4c","674638")]):
        result[name]=house(name,wall,roof,accent,i)
    result["tree"]=tree()
    return result


if __name__ == "__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--check",action="store_true")
    args=parser.parse_args()
    directory=ROOT/"models"
    directory.mkdir(parents=True,exist_ok=True)
    for name,(obj,mtl) in generate().items():
        path=directory/model_path(name)
        if not args.check:
            path.parent.mkdir(parents=True,exist_ok=True)
        for target,data in ((path,obj),(path.with_suffix(".mtl"),mtl)):
            if args.check:
                if not target.exists() or target.read_bytes()!=data:
                    raise SystemExit(f"Model differs from generator: {target}")
            else:
                target.write_bytes(data)
            print(("Checked " if args.check else "Wrote ")+str(target.relative_to(directory)))
