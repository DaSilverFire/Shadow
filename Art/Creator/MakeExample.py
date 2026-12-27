"""An original chipmunk built with ordinary geometry, outside the Shadow app.

python3 MakeExample.py DIRECTORY
The portable GLB uses named, weighted joints. The optional OBJ writes one
joint per group so an artist can see the same construction in a text editor.
"""
import argparse
import json
import math
from pathlib import Path
import struct

pi = math.pi
cos, sin = math.cos, math.sin
joints = {
    "Pelvis": (0,.48,.90), "Spine": (0,.03,.92), "Chest": (0,-.42,.94),
    "Neck": (0,-.49,1.04), "Head": (0,-.664,1.484), "Jaw": (0,-1.363,1.3)
}
for sign, side in ((1,".L"),(-1,".R")):
    for name, x, y, z in [
        ("Ear",.33,-.664,1.78),("Eye",.262,-1.22,1.429),("Gaze",.262,-1.26,1.429),
        ("Lid",.262,-1.31,1.429),("Arm",.28,-.43,.92),("Forearm",.30,-.34,.56),
        ("Hand",.31,-.50,.17),("Thigh",.262,.5,.897),("Shin",.32,.312,.571),
        ("Hock",.314,.642,.326),("Foot",.311,.529,.164)
    ]:
        joints[name+side]=(x*sign,y,z)

brush = [(0,.809,1.012),(.113,.934,1.045),(.247,1.032,1.092),(.383,1.107,1.165),
         (.507,1.167,1.268),(.617,1.212,1.392),(.709,1.242,1.535),(.779,1.262,1.691),
         (.818,1.274,1.858),(.82,1.276,2.03),(.839,1.206,2.185),(.915,1.08,2.274)]
for i, at in enumerate(brush):
    joints[f"Tail.{i+1:02d}"]=at
ids={name:i for i,name in enumerate(joints)}
# Link the weighted joints to a common pelvis. The bind positions above are
# absolute, whereas the transforms in glTF nodes are local to their parents.
parent={"Spine":"Pelvis","Chest":"Spine","Neck":"Chest","Head":"Neck","Jaw":"Head","Tail.01":"Pelvis"}
for side in (".L",".R"):
    for name in ("Ear","Eye","Lid"):
        parent[name+side]="Head"
    parent["Gaze"+side]="Eye"+side
    for origin,chain in [("Chest",["Arm","Forearm","Hand"]),("Pelvis",["Thigh","Shin","Hock","Foot"])]:
        for item in chain:
            parent[item+side]=origin
            origin=item+side
for n in range(2,13):
    parent[f"Tail.{n:02d}"]=f"Tail.{n-1:02d}"
assert set(joints)==set(parent)|{"Pelvis"}
colors={}

def swatch(word):
    if word not in colors:
        colors[word]=tuple(i/255 for i in bytes.fromhex(word))
    return colors[word]

def add(a,b):
    return tuple(x+y for x,y in zip(a,b))

def mul(a,f):
    return tuple(x*f for x in a)

def sub(a,b):
    return add(a,mul(b,-1))

def mix(a,b,f):
    return add(mul(a,1-f),mul(b,f))

def cross(a,b):
    x,y,z=a
    h,k,l=b
    return y*l-z*k, z*h-x*l, x*k-y*h

def unit(a):
    return mul(a,1/math.sqrt(sum(x*x for x in a)))

def ramp(a,b,v):
    x=max(0,min(1,(v-a)/(b-a)))
    return x*x*(3-2*x)

def blend(a,b,t):
    if t<=0: return a
    if t>=1: return b
    return {a:1-t,b:t}

def yup(p):
    x,y,z=p
    return x,z,-y

class Animal:
    def __init__(self):
        self.points=[]
        self.faces=[]
        self.parts=[]

    def put(self,p,n,color,skin):
        c=swatch(color) if isinstance(color,str) else color
        if isinstance(skin,str): skin={skin:1}
        v=list(skin.values())
        assert len(v)<=4 and abs(sum(v)-1)<.00001
        self.points.append((yup(p),yup(unit(n)),c,skin))
        return len(self.points)-1

    def rings(self,name,rows):
        start=len(self.faces)
        for a,b in zip(rows,rows[1:]):
            count=max(len(a),len(b))
            for i in range(count):
                j=(i+1)%count
                if len(a)==1: self.faces.append((a[0],b[j],b[i]))
                elif len(b)==1: self.faces.append((a[i],a[j],b[0]))
                else: self.faces.extend([(a[i],a[j],b[j]),(a[i],b[j],b[i])])
        self.parts.append((name,start,len(self.faces)))

    def oval(self,name,joint,center,radius,color,tilt=0,slices=24,stacks=16):
        a=math.radians(tilt)
        def rotate(x,y,z):
            return x*cos(a)+z*sin(a),y,z*cos(a)-x*sin(a)
        rings=[]
        for i in range(stacks+1):
            t=pi*(i/stacks-.5)
            ring=[]
            for j in range(1 if i in (0,stacks) else slices):
                phi=2*pi*j/slices
                u=(cos(t)*cos(phi),cos(t)*sin(phi),sin(t))
                p=add(center,rotate(*(x*r for x,r in zip(u,radius))))
                n=rotate(*(x/r for x,r in zip(u,radius)))
                pigment=color(*p) if callable(color) else color
                weights=joint(*p) if callable(joint) else joint
                ring.append(self.put(p,n,pigment,weights))
            rings.append(ring)
        self.rings(name,rings)

    def tail(self):
        rows=[]
        axis=(0,0,1)
        end=unit(sub(brush[9],brush[8]))
        path=[sub(brush[0],(.043,.07,.016))]+brush[:10]
        path.extend(add(brush[9],mul(end,d)) for d in (.071,.129,.164,.181))
        for i in range(len(path)):
            tangent=unit(sub(path[min(len(path)-1,i+1)],path[max(0,i-1)]))
            x=unit(cross(axis,tangent))
            axis=unit(cross(tangent,x))
            s=i/(len(path)-1)
            r=.116+.125*sin(pi*s)**.67
            if i>=10: r=(.181,.167,.126,.081,0)[i-10]
            count=1 if i in (0,len(path)-1) else 24
            ring=[]
            for j in range(count):
                phi=j*2*pi/count
                a=add(mul(axis,sin(phi)),mul(x,cos(phi)))
                p=path[i] if count==1 else add(path[i],mul(a,r))
                n=mul(tangent,1 if i else -1) if count==1 else a
                tone="FFEAC1" if i>=10 else "683227" if i>=8 else "D57735"
                bone=max(1,min(10,i))
                weights=blend(f"Tail.{max(1,bone-1):02d}",f"Tail.{bone:02d}",.54) if bone>1 else "Tail.01"
                ring.append(self.put(p,n,tone,weights))
            rows.append(ring)
        self.rings("Brush",rows)

    def design(self):
        cream=swatch("FFE7B1")
        brown=swatch("813E28")
        russet=swatch("CE6A30")
        def body(x,y,z):
            c=mix(russet,cream,ramp(.98,.71,z-.12*y))
            stripe=ramp(.89,1.075,z)
            c=mix(c,cream,ramp(.088,.037,abs(abs(x)-.254))*stripe)
            return mix(c,brown,ramp(.111,.068,min(abs(x),abs(abs(x)-.368)))*stripe)
        def skin(x,y,z):
            return blend("Chest","Spine",ramp(-.5,.05,y)) if y<.05 else blend("Spine","Pelvis",ramp(.05,.53,y))
        self.oval("Back",skin,(0,.083,.855),(.51,.913,.507),body,slices=76,stacks=40)
        self.oval("Bib","Chest",(0,-.57,.845),(.406,.299,.392),"FFE6AD",slices=40)
        self.tail()
        def face(x,y,z):
            c=mix(swatch("D47737"),swatch("EF9A49"),ramp(-.67,-1.2,y))
            c=mix(c,cream,ramp(1.355,1.23,z-.11*x*x))
            c=mix(c,brown,ramp(.076,.29,z-1.67)*ramp(.168,.069,abs(x)))
            band=abs(z-1.458-.141*x*x)
            c=mix(c,brown,ramp(.144,.099,band)*ramp(.036,.217,abs(x)))
            stripe=abs(band-.175)
            return mix(c,cream,ramp(.089,.041,stripe)*ramp(.073,.296,abs(x)))
        self.oval("Crown","Head",(0,-.662,1.485),(.676,.579,.591),face,slices=96,stacks=62)
        for s,side in ((1,".L"),(-1,".R")):
            ear="Ear"+side
            self.oval("Ear",ear,(s*.446,-.607,1.966),(.184,.135,.254),"8A492B",s*26)
            self.oval("Concha",ear,(s*.456,-.706,1.993),(.113,.051,.174),"EEAA81",s*26)
            self.oval("Cheek","Head",(s*.383,-.955,1.298),(.302,.222,.231),"FFE5AD",s*12,44,22)
            self.oval("Muzzle","Head",(s*.089,-1.204,1.31),(.143,.116,.089),"FFF1CA",s*9)
            self.oval("Eye","Eye"+side,(s*.262,-1.19,1.456),(.146,.091,.164),"35202A",s*7,36)
            self.oval("Iris","Eye"+side,(s*.26,-1.219,1.444),(.12,.077,.139),"AD5F29",s*7,36)
            self.oval("Gaze","Gaze"+side,(s*.25,-1.247,1.47),(.102,.067,.115),"251926")
            self.oval("Shine","Gaze"+side,(s*.25-.037,-1.302,1.515),(.031,.014,.032),"FFFFF6",slices=14,stacks=8)
            self.oval("Fleck","Gaze"+side,(s*.25+.037,-1.305,1.434),(.014,.009,.014),"FFD891",slices=12,stacks=8)
            self.oval("Closed","Lid"+side,(s*.26,-1.065,1.452),(.094,.024,.022),"492329",s*7)
            self.oval("Brow","Head",(s*.234,-1.134,1.698),(.082,.036,.036),"FFDC96",-s*14)
            for i in (-1,0,1):
                self.oval("Dots","Head",(s*(.365+.054*i),-1.169,1.324+.024*(i==0)),
                          (.015,.014,.015),"BF6C35",slices=12,stacks=8)
            for back in (False,True):
                roots=["Thigh","Shin","Hock","Foot"] if back else ["Arm","Forearm","Hand"]
                arm=[part+side for part in roots]
                for j,b in enumerate(arm[:-1]):
                    base,tip=joints[b],joints[arm[j+1]]
                    c=mix(base,tip,.47)
                    r=.194 if j==0 else .143
                    self.oval(b,b,c,(r,.222 if back else .169,.283 if not j else .254),
                              "BD5D2A" if not j else "A95029")
                paw=arm[-1]
                c=add(joints[paw],(0,-.047,0))
                self.oval("Paw",paw,c,(.177,.241,.153),"FFE6AD")
                for k in (-1,0,1):
                    self.oval("Pad",paw,add(c,(.076*k,-.131,-.11)),(.036,.044,.026),
                              "8D533C",slices=12,stacks=8)
                self.oval("Bean",paw,add(c,(0,.026,-.139)),(.082,.076,.029),"995441",slices=14,stacks=8)
        self.oval("Nose","Head",(0,-1.307,1.355),(.079,.053,.047),"422330")
        self.oval("Mouth","Jaw",(0,-1.293,1.267),(.052,.029,.055),"63283B")
        return self

    def glb(self):
        data=bytearray()
        views,accessors=[],[]
        def buffer(fmt,rows,component,kind,measure=False):
            start=len(data)
            for row in rows: data.extend(struct.pack("<"+fmt,*row))
            record=dict(bufferView=len(views),componentType=component,count=len(rows),type=kind)
            if measure:
                record.update(min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows))))
            views.append(dict(buffer=0,byteOffset=start,byteLength=len(data)-start))
            data.extend(bytes(-len(data)%4))
            accessors.append(record)
            return len(accessors)-1
        def pad(row):
            return row+[0]*(4-len(row))
        linear=lambda c: c/12.92 if c<=.04045 else ((c+.055)/1.055)**2.4
        attrs=dict(POSITION=buffer("3f",[p for p,n,c,w in self.points],5126,"VEC3",True),
            NORMAL=buffer("3f",[n for p,n,c,w in self.points],5126,"VEC3"),
            COLOR_0=buffer("3f",[tuple(map(linear,c)) for p,n,c,w in self.points],5126,"VEC3"),
            JOINTS_0=buffer("4B",[pad([ids[k] for k in w]) for p,n,c,w in self.points],5121,"VEC4"),
            WEIGHTS_0=buffer("4f",[pad(list(w.values())) for p,n,c,w in self.points],5126,"VEC4"))
        indices=buffer("I",[(k,) for face in self.faces for k in face],5125,"SCALAR")
        nodes=[]
        matrices=[]
        for name,p in joints.items():
            x,y,z=yup(p)
            delta=sub(p,joints[parent[name]]) if name in parent else p
            node=dict(name=name,translation=list(yup(delta)))
            children=[ids[k] for k in parent if parent[k]==name]
            if children: node["children"]=children
            nodes.append(node)
            matrices.append((1,0,0,0,0,1,0,0,0,0,1,0,-x,-y,-z,1))
        inverse=buffer("16f",matrices,5126,"MAT4")
        skin=dict(joints=list(range(len(nodes))),inverseBindMatrices=inverse,skeleton=ids["Pelvis"])
        nodes.append(dict(mesh=0,skin=0,name="Acorn"))
        gltf=dict(asset=dict(version="2.0",generator="Shadow creator example"),scene=0,
            scenes=[dict(nodes=[ids["Pelvis"],len(nodes)-1])],nodes=nodes,skins=[skin],
            meshes=[dict(primitives=[dict(attributes=attrs,indices=indices,material=0)])],
            materials=[dict(pbrMetallicRoughness=dict(metallicFactor=0,roughnessFactor=.68))],
            accessors=accessors,bufferViews=views,buffers=[dict(byteLength=len(data))])
        text=json.dumps(gltf,separators=(",",":")).encode()
        text+=b" "*(-len(text)%4)
        return (struct.pack("<4s4I",b"glTF",2,28+len(text)+len(data),len(text),0x4e4f534a)+
                text+struct.pack("<2I",len(data),0x004e4942)+data)

    def obj(self):
        for p,n,c,w in self.points:
            yield "v "+" ".join("%.6g"%v for v in p+c)
            yield "vn "+" ".join("%.6g"%v for v in n)
        for part,start,end in self.parts:
            last=None
            for face in self.faces[start:end]:
                w=self.points[face[0]][3]
                bone=max(w,key=w.get)
                if bone!=last:
                    yield "o "+bone+":"+part
                    last=bone
                yield "f "+" ".join(f"{k+1}//{k+1}" for k in face)

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination",type=Path)
    parser.add_argument("--obj",action="store_true")
    args=parser.parse_args()
    args.destination.mkdir(parents=True,exist_ok=True)
    model=Animal().design()
    (args.destination/"Acorn.glb").write_bytes(model.glb())
    if args.obj: (args.destination/"Acorn.obj").write_text("\n".join(model.obj())+"\n")
    print("Acorn",len(model.points),"vertices and",len(model.faces),"triangles")
