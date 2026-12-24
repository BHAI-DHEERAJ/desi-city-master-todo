"""Convert the checked-in, licensed GLB sources to editable OBJ/MTL.

This is a format conversion tool. It does not synthesize models. Run with
--extract first, then convert color images using convert_model_textures.ps1.
"""
import argparse
import json
import math
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1] / 'models' / 'imported'
IDENTITY = [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]
COMP = {5120:'b',5121:'B',5122:'h',5123:'H',5125:'I',5126:'f'}
COUNT = {'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}


def mul(a,b):
    return [sum(a[k*4+r]*b[c*4+k] for k in range(4)) for c in range(4) for r in range(4)]


def point(m,p):
    return tuple(sum(m[c*4+r]*p[c] for c in range(3))+m[12+r] for r in range(3))


def cross(a,b):
    return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])


def unit(v):
    n=math.sqrt(sum(x*x for x in v))
    return tuple(x/n for x in v) if n>1e-15 else (0,1,0)


def normal(m,n):
    a,b,c=(m[0:3],m[4:7],m[8:11])
    cols=(cross(b,c),cross(c,a),cross(a,b))
    det=sum(a[i]*cols[0][i] for i in range(3))
    if abs(det)<1e-15: return unit(n)
    return unit(tuple(sum(cols[j][i]*n[j] for j in range(3))/det for i in range(3)))


def matrix(node):
    if 'matrix' in node: return node['matrix']
    x,y,z,w=node.get('rotation',[0,0,0,1]); sx,sy,sz=node.get('scale',[1,1,1])
    tx,ty,tz=node.get('translation',[0,0,0])
    return [(1-2*y*y-2*z*z)*sx,(2*x*y+2*z*w)*sx,(2*x*z-2*y*w)*sx,0,
            (2*x*y-2*z*w)*sy,(1-2*x*x-2*z*z)*sy,(2*y*z+2*x*w)*sy,0,
            (2*x*z+2*y*w)*sz,(2*y*z-2*x*w)*sz,(1-2*x*x-2*y*y)*sz,0,tx,ty,tz,1]


class Glb:
    def __init__(self,path):
        b=path.read_bytes(); magic,version,_=struct.unpack_from('<4sII',b)
        if magic!=b'glTF' or version!=2: raise ValueError('Expected GLB 2')
        size,kind=struct.unpack_from('<II',b,12)
        if kind!=0x4e4f534a: raise ValueError('Missing JSON chunk')
        self.doc=json.loads(b[20:20+size]); pos=20+size
        n,kind=struct.unpack_from('<II',b,pos)
        if kind!=0x004e4942: raise ValueError('Missing binary chunk')
        self.bin=b[pos+8:pos+8+n]

    def view(self,i):
        v=self.doc['bufferViews'][i]; start=v.get('byteOffset',0)
        return self.bin[start:start+v['byteLength']]

    def accessor(self,i):
        a=self.doc['accessors'][i]
        if 'sparse' in a: raise ValueError('Sparse accessors are unsupported')
        v=self.doc['bufferViews'][a['bufferView']]; fmt='<'+COMP[a['componentType']]*COUNT[a['type']]
        size=struct.calcsize(fmt); stride=v.get('byteStride',size)
        start=v.get('byteOffset',0)+a.get('byteOffset',0)
        rows=[struct.unpack_from(fmt,self.bin,start+j*stride) for j in range(a['count'])]
        if a.get('normalized') and a['componentType']!=5126:
            limit={5120:127,5121:255,5122:32767,5123:65535}[a['componentType']]
            rows=[tuple(max(-1,x/limit) for x in row) for row in rows]
        return rows

    def worlds(self):
        nodes=self.doc['nodes']; worlds={}
        def visit(i,parent):
            worlds[i]=mul(parent,matrix(nodes[i]))
            for child in nodes[i].get('children',[]): visit(child,worlds[i])
        scene=self.doc['scenes'][self.doc.get('scene',0)]
        for i in scene['nodes']: visit(i,IDENTITY)
        return worlds


def joint_group(name):
    n=name.lower().replace('_','').replace('.','')
    left=('left' in n or n.endswith('l')); right=('right' in n or n.endswith('r'))
    if not (left or right): return 0
    if any(s in n for s in ('thigh','upleg','shin','leg','foot','toe','calf')): return 2 if left else 1
    if any(s in n for s in ('arm','hand','shoulder','clavicle','finger','thumb','index','middle','ring','pinky')):
        return 4 if left else 3
    return 0


def export(folder,extract=False):
    g=Glb(folder/'source.glb'); d=g.doc; worlds=g.worlds()
    color_indices={m.get('pbrMetallicRoughness',{}).get('baseColorTexture',{}).get('index') for m in d.get('materials',[])}-{None}
    if len(color_indices)>1: raise ValueError(f'{folder.name}: multiple color textures need an atlas')
    color_image=None
    if color_indices:
        tex=d['textures'][next(iter(color_indices))]; image=d['images'][tex['source']]
        ext={'image/png':'.png','image/jpeg':'.jpg'}[image['mimeType']]
        color_image=folder/('color'+ext)
        if extract: color_image.write_bytes(g.view(image['bufferView']))
    if extract: return
    texture_size=folder/'texture_size.json'
    if color_image:
        if not texture_size.exists(): raise ValueError(f'{folder.name}: convert textures first')
        tw,th=json.loads(texture_size.read_text())
    materials=d.get('materials',[]); mtl=[]
    for i,m in enumerate(materials):
        p=m.get('pbrMetallicRoughness',{}); c=p.get('baseColorFactor',[1,1,1,1])
        mtl.extend([f'newmtl mat_{i}', 'Kd '+' '.join(f'{x:.6f}' for x in c[:3])])
        if 'baseColorTexture' in p and color_image: mtl.append('map_Kd '+color_image.name)
    (folder/'model.mtl').write_text('\n'.join(mtl)+'\n',encoding='utf-8')
    parts=[]
    for ni,world in worlds.items():
        node=d['nodes'][ni]
        if 'mesh' not in node: continue
        skin=d.get('skins',[])[node['skin']] if 'skin' in node else None
        joint_mats=[]; groups=[]
        if skin:
            inv=g.accessor(skin['inverseBindMatrices']) if 'inverseBindMatrices' in skin else [IDENTITY]*len(skin['joints'])
            joint_mats=[mul(worlds[j],inv[k]) for k,j in enumerate(skin['joints'])]
            groups=[joint_group(d['nodes'][j].get('name','')) for j in skin['joints']]
        for prim in d['meshes'][node['mesh']]['primitives']:
            if prim.get('mode',4)!=4: raise ValueError('Only triangles supported')
            attrs=prim['attributes']; pos=g.accessor(attrs['POSITION'])
            indices=[r[0] for r in g.accessor(prim['indices'])] if 'indices' in prim else list(range(len(pos)))
            if 'NORMAL' in attrs: ns=g.accessor(attrs['NORMAL'])
            else:
                ns=[[0,0,0] for _ in pos]
                for t in range(0,len(indices),3):
                    a,b,c=indices[t:t+3]
                    u=tuple(pos[b][i]-pos[a][i] for i in range(3))
                    v=tuple(pos[c][i]-pos[a][i] for i in range(3)); n=cross(u,v)
                    for j in (a,b,c):
                        for i in range(3): ns[j][i]+=n[i]
                ns=[unit(n) for n in ns]
            uv=g.accessor(attrs['TEXCOORD_0']) if 'TEXCOORD_0' in attrs else [(0,0)]*len(pos)
            js=g.accessor(attrs['JOINTS_0']) if skin and 'JOINTS_0' in attrs else None
            ws=g.accessor(attrs['WEIGHTS_0']) if js else None
            out=[]
            for k,p in enumerate(pos):
                if js:
                    weights=ws[k]; joints=js[k]; total=sum(weights) or 1
                    ps=[point(joint_mats[j],p) for j in joints]
                    vs=[normal(joint_mats[j],ns[k]) for j in joints]
                    p=tuple(sum(ps[j][a]*weights[j] for j in range(4))/total for a in range(3))
                    n=unit(tuple(sum(vs[j][a]*weights[j] for j in range(4)) for a in range(3)))
                    group=groups[joints[max(range(4),key=lambda j:weights[j])]]
                else:
                    p=point(world,p); n=normal(world,ns[k]); group=0
                out.append((p,n,uv[k],group))
            parts.append((out,indices,prim.get('material',0)))
    allp=[v[0] for part,_,_ in parts for v in part]
    lo=[min(p[i] for p in allp) for i in range(3)]; hi=[max(p[i] for p in allp) for i in range(3)]
    # glTF is Y-up. Rotate long X-axis vehicles so the nose lies along -Z.
    character=folder.name in ('man','woman_a','woman_b','woman_c')
    swap=not character and hi[0]-lo[0]>hi[2]-lo[2]
    def orient(p): return (p[2],p[1],-p[0]) if swap else (-p[0],p[1],-p[2])
    oriented=[orient(p) for p in allp]
    low=[min(p[i] for p in oriented) for i in range(3)]; high=[max(p[i] for p in oriented) for i in range(3)]
    extent=[high[i]-low[i] for i in range(3)]
    target=1.91 if character else (2.10 if 'scooter' in folder.name or folder.name=='motorcycle' else 4.2)
    scale=target/(extent[1] if character else extent[2]); dims=[x*scale for x in extent]
    if character: dims=[0.94,1.91,0.52]
    center=((low[0]+high[0])/2,low[1],(low[2]+high[2])/2)
    lines=['# Converted from source.glb; see source.json for attribution.',
           '# dimensions '+' '.join(f'{x:.6f}' for x in dims),'mtllib model.mtl','s 1']
    offset=0; last_group=None
    for verts,indices,mat in parts:
        lines.append(f'usemtl mat_{mat}')
        for p,n,uv,group in verts:
            p=orient(p); n=orient(n)
            if group!=last_group:
                lines.append(f'# joint_group {group}'); last_group=group
            lines.append('v '+' '.join(f'{(p[i]-center[i])*scale:.6f}' for i in range(3)))
        for p,n,uv,group in verts:
            if color_image:
                textured='baseColorTexture' in materials[mat].get('pbrMetallicRoughness',{})
                # PPM has a one-pixel white border; it is flipped for OpenGL.
                u=(1+uv[0]*(tw-2))/tw if textured else 0.5/tw
                v=(1+uv[1]*(th-2))/th if textured else 0.5/th
            else: u,v=uv[0],1-uv[1]
            lines.append(f'vt {u:.7f} {v:.7f}')
        for p,n,uv,group in verts:
            n=orient(n); lines.append('vn '+' '.join(f'{x:.6f}' for x in n))
        for i in range(0,len(indices),3):
            if len(set(indices[i:i+3]))<3: continue
            a,b,c=(verts[indices[i+j]][0] for j in range(3))
            n=cross(tuple((b[k]-a[k])*scale for k in range(3)),tuple((c[k]-a[k])*scale for k in range(3)))
            if sum(x*x for x in n)<1e-15: continue
            ids=[offset+indices[i+j]+1 for j in range(3)]
            lines.append('f '+' '.join(f'{n}/{n}/{n}' for n in ids))
        offset+=len(verts)
    (folder/'model.obj').write_text('\n'.join(lines)+'\n',encoding='utf-8')
    print(folder.name,offset,'vertices', 'dimensions',*[round(x,3) for x in dims])


if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--extract',action='store_true'); args=parser.parse_args()
    for folder in sorted(ROOT.iterdir()):
        if folder.is_dir() and (folder/'source.glb').is_file(): export(folder,args.extract)
