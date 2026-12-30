"""Construct fitted rest meshes, weights and material coordinates for Blender and the native player.

The original bind matrices, sole inlays, feet and motion indices stay fixed.
Run on an empty staging folder and review the scenes before shipping any files.
"""
from pathlib import Path
import argparse
import sys
import struct
import zlib
import numpy as np

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import pond
import playroom
from coats import BOOK,BASES,WILDCATS,POND,PLAYROOM,body,head,tail,rgb,blend,smooth
from pocket import SHIFT, FAMILIES
from surface import bridge_head,closed,normals,surface_y,shell,sweep

VERTEX=np.dtype([("co","<f4",3),("n","<f4",3),("dye","<f4",2),("bone","u1",4),("w","u1",4)])
CENTRE=np.array([0.,-.664,1.484])
SPECIES={"cat":0, "squirrel":8, "skunk":9, "hamster":10, "guineaPig":11, "wolf":12, "bear":13, "dog":1,"fox":2,"rabbit":3,"redPanda":4,"raccoon":5,"otter":6,"ferret":7}


def paint(v,dye):
    r,g,b=np.rint(np.clip(dye,0,1)*255).T
    v['dye'][:,0]=r*256+g
    v['dye'][:,1]=b


def mesh(points,tri,first,second,amount,color):
    v=np.zeros(len(points),dtype=VERTEX)
    v['co']=points
    v['n']=normals(points,tri)
    weight=np.rint(np.clip(amount,0,1)*255).astype('u1')
    v['bone'][:,0]=first
    v['bone'][:,1]=second
    v['w'][:,0]=255-weight
    v['w'][:,1]=weight
    high=weight>127
    for attr in ['bone','w']:
        v[attr][high,:2]=v[attr][high,:2][:,::-1]
    v['bone'][v['w']==0]=0
    paint(v,color)
    return v


def dye_ear(v,key):
    d=BOOK[key]
    base,milk,points,*_=d.palette
    px=v['co'].astype(float)
    x,y,z=px.T.copy()
    sign=np.sign(x)
    if key in ("Copper", "Dottie"):
        hang=smooth(1.96,1.39,z)
        px[:,0]+=sign*(.033*hang-.036*smooth(1.68,2.07,z))
        px[:,1]-=.043*hang
        px[:,2]-=.127*hang
        dye=blend(base,points,.271+.198*smooth(2.073,1.39,z))
    elif d.silhouette in ("silk","wire","retriever","collie","velvet","sighthound"):
        import riverside
        dye=riverside.ear(px,key,d)
    elif key=="Fifi":
        ends=smooth(1.952,1.413,z)
        px[:,0]+=sign*(.057*ends+.022*ends*np.sin(y*20)*np.sin(z*19+x*15))
        px[:,1]+=(y+.712)*ends*.19+.031*np.sin(16*x+25*z)*ends
        px[:,2]-=.037*ends
        px[:,2]+=.019*ends*np.sin(x*22)*np.cos(y*21)
        dye=blend(base,points,.23+.27*ends+.107*np.sin(28*x+41*y)*np.cos(17*z+4*x))
    elif key=="Bean":
        px[:,0]+=.043*sign*smooth(1.934,1.674,z)
        px[:,1]-=.144*smooth(1.898,1.684,z)
        px[:,2]-=.084*smooth(.449,.723,np.abs(x))
        dye=blend(points,base,.169*smooth(1.629,2.045,z))
    else:
        px[:,2]-=.034*smooth(1.948,1.602,z)
        dye=blend(points,milk,smooth(.02,-.018,np.hypot((y+.67)*.58,(z-1.42)*.8)-.069)*smooth(.01,.5,sign))
    paint(v,dye)
    v['co']=px


def iris_pixels(side,hue,dog):
    # The original circular artwork layout. The runtime can narrow or
    # dilate the pupil and independently move the two lens glints.
    v,u=np.mgrid[0:side,0:side]
    x,y=(u+.5)/side*2-1,(v+.5)/side*2-1
    pupil=rgb("211D2A") if dog else rgb("272437")
    lit=smooth(-.84,.91,y)
    ring=blend(hue*.79,hue+(1-hue)*.32,lit)
    field=blend(pupil,ring,smooth(.682,.754,np.hypot(x,y)))
    glint=1-smooth(.141,.186,np.hypot(x+.302,y+.367))
    if not dog: glint*=.73
    field=blend(field,rgb("FFFBEC"),glint)
    rgba=np.concatenate((np.clip(field,0,1),np.ones((side,side,1))),axis=2)
    return np.rint(rgba*255).astype('u1')


def sculpt(source,key,dest):
    d=BOOK[key]
    original=(source/(d.base+".cat")).read_bytes()
    assert original[:8]==b"SHDWCAT1"
    bones,clips,nchan,frames,vc,ic,pc,mc,images,side,*off=struct.unpack_from('<20I',original,48)
    assert (bones,clips,nchan,side)==(48,59,139,256)
    data=memoryview(original)[128:]
    rest=np.frombuffer(data,"<f4",bones*16,off[1]).reshape(-1,4,4).astype(float)
    old=np.frombuffer(data,VERTEX,vc,off[5])
    oldtris=np.frombuffer(data,'<u4',ic,off[6])
    parts=np.frombuffer(data,'<u4',pc*4,off[7]).reshape(-1,4).copy()
    paints=bytearray(data[off[8]:off[9]])
    textures=np.frombuffer(data,"u1",images*side*side*4,off[9]).reshape(images,side,side,4).copy()
    tracks=np.frombuffer(data,'<f4',nchan*frames,off[4]).reshape(frames,nchan).copy()
    rows=bytearray(data[off[3]:off[4]])
    groups=[]
    def region(i):
        start,n,*_=parts[i]
        tris=oldtris[start:start+n].reshape(-1,3)
        low,high=tris.min(),tris.max()
        return old[low:high+1].copy(),(tris-low).copy()

    # Sculpt the head and both ears in one continuous surface.
    def new(x,y,z):return bridge_head(x,y,z,**d.params())
    def was(x,y,z):return shell(x,y,z,BASES[d.base])
    studio=playroom if key in PLAYROOM else pond if key in POND else None
    if studio:
        q,tri=studio.crown(new,d)
    else:
        q,tri=closed(new,(-1.077,-1.101,-.718),(1.077,.808,1.558),step=.023)
    a=np.abs(q[:,0])
    if key in PLAYROOM:
        lift=playroom.ear_weight(q,d)
    elif key in POND:
        lift=pond.frond_weight(q,d)
    elif d.ears=="lop":
        lift=smooth(.493,.779,a)*smooth(-.462,-.218,q[:,1])
    elif d.species=="rabbit":
        lift=smooth(.376,.825,q[:,2])*smooth(.041,.167,a)
    elif key in WILDCATS:
        ex,ez,_,height,*_=d.ears
        lift=smooth(ez-height*.74,ez+.058,q[:,2])*smooth(ex-.216,ex+.014,a)
        if key=="Leo":lift*=smooth(-.165,.095,-q[:,1])
    elif d.species in FAMILIES:
        ex,ez,_,height,*_=d.ears
        lift=smooth(ez-height,ez+.041,q[:,2])*smooth(ex-.171,ex+.029,a)
    elif d.silhouette in ("otter","skunk"):
        lift=smooth(.175,.425,q[:,2])*smooth(.281,.541,a)
    elif d.silhouette in ("panda","raccoon","tuft","bear"):
        lift=smooth(.276,.617,q[:,2])*smooth(.228,.465,a)
    elif d.ears:
        lift=smooth(.229,.80*d.ears[1],q[:,2])*smooth(.111,.298,a)
    else:lift=np.zeros(len(q))
    positions=q+CENTRE
    if d.base=="Frankie":
        # The original dachshund carries its skull farther forward and
        # flatter. Preserve the same transform on the eyelids and snout.
        positions[:,1]-=.157
        positions[:,2]=CENTRE[2]-.019+.927*q[:,2]
    crown=mesh(positions,tri,5,np.where(q[:,0]>0,7,12),lift,head(q,key))
    _,_,_,iris,page,border=d.palette
    assert page@np.array([.2126,.7152,.0722])>.6
    # Repaint the continuous body without moving a single toe.
    v,indices=region(0)
    pts=v['co'].astype(float)
    dye=body(pts,key)
    assert np.max(np.abs(pts[v['co'][:,2]<.165]-v['co'][v['co'][:,2]<.165]))==0
    v['co']=pts
    v['n']=normals(pts,indices)
    paint(v,dye)
    if studio:
        v,indices=studio.details(v,indices,d,mesh)
    groups.append((v,indices))
    pts,indices,joint,t=sweep(rest,*d.tail)
    fin=pond.tail_shape(pts,t,rest,d) if key in POND else None
    j=np.floor(joint).astype(int)
    color=tail(t,key)
    if fin is not None:
        color=fin
    v=mesh(pts,indices,31+j,np.minimum(42,32+j),joint-j,color)
    if key in PLAYROOM:
        v,indices=playroom.plume(v,indices,d,mesh)
    groups.extend([(v,indices),(crown,tri)])
    # Slip each lens along its normal onto the shell. Rabbits look a little farther out.
    for i in range(3,pc):
        v,indices=region(i)
        if studio and i==3:
            studio.nose(v,indices,d,paint)
        elif d.species not in ("cat","rabbit") and i==3:
            v['co'][:,0]*=d.nose
            v['co'][:,1]-=d.head[3]-BASES[d.base][3]+(SHIFT if d.species=="ferret" else 0)
            v['n']=normals(v['co'].astype(float),indices)
        elif i in (4,5) and d.base in ("Sunny","Bruno","Pepper","Frankie"):
            dye_ear(v,key)
            v['n']=normals(v['co'].astype(float),indices)
        elif i<pc-1:
            x,_,z=(v['co'].astype(float)-CENTRE).T
            if d.base=="Frankie": z=(z+.019)/.927
            shifted=x
            if d.species=="rabbit" and v['bone'][0,0]!=6:
                shifted=.963*(x-np.sign(x)*.262)+np.sign(x)*.323
                v['co'][:,0]=shifted
            if studio and v["bone"][0,0]!=6:
                studio.eyes(v["co"],CENTRE,new,was,d)
                v["n"]=normals(v["co"].astype(float),indices)
            else:
                v['co'][:,1]+=surface_y(shifted,z,new)-surface_y(x,z,was)
        groups.append((v,indices))
    canine = d.species not in ("cat","rabbit")
    if not canine:
        # Soft studio lighting from the white longhair. Pebble's cool
        # velvet map would turn the snowy coats grey.
        light=(source/"Mochi.cat").read_bytes()
        index=128+struct.unpack_from("<I",light,124)[0]
        textures[0]=np.frombuffer(light,"u1",side*side*4,index).reshape(side,side,4)
    textures[1]=pond.iris_pixels(side,d) if key in POND else iris_pixels(side,iris,canine)
    for i in range(mc):
        kind=struct.unpack_from('<I',paints,i*32)[0]
        if kind in (4,5):
            color=border if kind==4 else page
            struct.pack_into('<4f',paints,i*32+16,*color,.73 if kind==4 else 1.)
    if not canine:
        struct.pack_into('<4f',paints,1*32+16,*rgb("50303B"),1.)
        struct.pack_into('<4f',paints,3*32+16,*rgb("302537"),1.)
    elif key in ("Bean","Ranger","Cinder","Rowan","Radar","Bandit","Ash","Nutmeg","Saffron","Jun",
                  "Brook","Kelp","Noodle","Pretzel","Schnitzel","Onyx","Kodiak"):
        struct.pack_into('<4f',paints,1*32+16,*rgb("F9D592"),1.)
    # Keep bit 0 compatible with older consumers. The other reserved word
    # gives the actor, so no nickname or translation controls behaviour.
    struct.pack_into('<II',rows,72,int(canine),SPECIES[d.species])
    voice=b""
    if d.species=="cat":
        first=off[4]+nchan*frames*4
        voice=bytes(data[first:off[5]])
    else:
        struct.pack_into('<II',rows,12*80+72,0,0)
    if key=="Bean":
        # Curl the end back above the rump. Preserve rotations already
        # on the first three joints and carry the tip through a gentle wobble.
        chain=tracks[:,34:70].reshape(frames,12,3)
        for j in range(2,12):
            u=(j-1)*1.145
            chain[:,j]=chain[:,j-1]+np.asarray([.044*np.cos(u*.45),.144*np.cos(u),.144*np.sin(u)])
    if key=="Yuzu":
        chain=tracks[:,34:70].reshape(frames,12,3)
        for j in range(3,12):
            u=(j-3)*.64+1.49
            chain[:,j]=chain[:,j-1]+np.asarray([-.048,.135*np.cos(u),.15*np.sin(u)])
    if d.species in ("wolf","otter","ferret") or key in ("Brie","Scout","Dash","Ranger","Brook","Kelp","Skipper","Noodle","Pearl","Churro"):
        # Both carry their tails lower than the husky and spotted puppy.
        # Preserve a trace of the puppy's upward flick in the Dalmatian.
        ref=(source/"Sunny.cat").read_bytes()
        trackoffset=128+struct.unpack_from('<I',ref,104)[0]
        sunny=np.frombuffer(ref,'<f4',frames*nchan,trackoffset).reshape(frames,nchan)[:,34:70]
        if key=="Dash":
            track=tracks[:,34:70].reshape(frames,12,3)
            # Swing each segment individually to retain its rest length.
            for j in reversed(range(1,12)):
                prior=sunny[:,3*j:3*j+3]-sunny[:,3*j-3:3*j]
                old=track[:,j]-track[:,j-1]
                direction=.69*prior+.31*old
                track[:,j]=direction*(np.linalg.norm(old,axis=1)/np.maximum(1.e-6,np.linalg.norm(direction,axis=1)))[:,None]
            track[:]=np.cumsum(track,axis=1)
        else:tracks[:,34:70]=sunny
    if key=="Ranger":
        # Keep the long muzzle level enough that the chin does not change
        # the far silhouette on a bark. Ease into the limit on both yaps.
        slot=next(i for i in range(clips) if rows[80*i:80*i+12].rstrip(b'\0')==b'meow')
        n,first=struct.unpack_from('<2I',rows,slot*80+56)
        pitch=tracks[first:first+n,12]
        pitch[:]+=12.50*smooth(-18.,-39.,pitch)

    if key in POND:
        pond.carriage(tracks,d,rows)
    elif key in PLAYROOM:
        playroom.carriage(tracks,d,rows)

    positions,faces=[],[]
    nv=ni=0
    for i,(block,arr) in enumerate(groups):
        assert np.all(block['w'].sum(axis=1)==255)
        assert np.all(block['bone']<48)
        assert np.all(np.isfinite(block['co'])) and np.all(np.isfinite(block['n']))
        assert np.min(arr)>=0 and np.max(arr)<len(block)
        parts[i,:2]=[ni,arr.size]
        positions.append(block)
        faces.append(arr.astype('<u4')+nv)
        nv+=len(block);ni+=arr.size
    assert len(groups)==pc
    payload=bytearray()
    offsets=[]
    for item in [data[off[i]:off[i+1]] for i in range(3)]+[
            rows,tracks.tobytes()+voice,np.concatenate(positions).tobytes(),
            np.concatenate(faces).tobytes(),parts.tobytes(),paints,textures.tobytes()]:
        payload.extend(bytes((-len(payload))%16))
        offsets.append(len(payload));payload.extend(item)
    header=struct.pack('<8sII32s20I',b"SHDWCAT1",1,zlib.crc32(payload),key.encode(),bones,clips,nchan,frames,
                       nv,ni,pc,mc,images,side,*offsets)
    target=dest/(key+".cat")
    assert target.resolve()!=(source/(key+".cat")).resolve()
    target.write_bytes(header+payload)
    print(key,d.breed,nv,ni//3,"zone",q.min(axis=0).round(2),q.max(axis=0).round(2),flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("names",nargs="*")
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    for key in args.names or BOOK:sculpt(args.source,key,args.output)
