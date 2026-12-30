"""Closed skinned solids for Shadow's companion rigs, in their rest space."""
import math
import numpy as np


def smooth(a,b,t):
    x=np.clip((t-a)/(b-a),0,1)
    return x*x*(3-2*x)


def union(a,b,r):
    d=np.maximum(0,r-np.abs(a-b))
    return np.minimum(a,b)-.25*d*d/r


def ball(x,y,z,r):
    return (np.sqrt((x/r[0])**2+(y/r[1])**2+(z/r[2])**2)-1)*np.minimum(np.minimum(r[0],r[1]),r[2])


def slope(field, xyz):
    return np.column_stack([(field(*(xyz+d).T)-field(*(xyz-d).T))/2e-4 for d in np.eye(3)*1e-4])


def weave(field,low,high,step):
    # Reuse the same surface-net construction as the original cats. Sparse
    # axes keep the working volume small for the longer rabbit ears.
    shape=tuple(math.ceil((b-a)/step)+1 for a,b in zip(low,high))
    axes=np.indices(shape,sparse=True)
    value=field(*(low[k]+step*axes[k].astype('f4') for k in range(3)))
    counts=np.zeros(np.prod(shape),np.int32)
    crossings=np.zeros((counts.size,3))
    faces=[]
    unit=np.eye(3,dtype=int)
    for axis in range(3):
        a,b=[np.take(value,np.arange(shape[axis]-1)+off,axis=axis) for off in (0,1)]
        cells=np.nonzero((a<0)!=(b<0))
        start=np.column_stack(cells)
        intercept=start+(a[cells]/(a[cells]-b[cells]))[:,None]*unit[axis]
        u,v=unit[(axis+1)%3],unit[(axis+2)%3]
        quad=np.column_stack([np.ravel_multi_index((start-shift).T,shape) for shift in (0*u,u,u+v,v)])
        for i in quad.T:
            np.add.at(crossings,i,intercept)
            np.add.at(counts,i,1)
        inward=a[cells]>0
        quad[inward]=quad[inward][:,::-1]
        faces.append(quad)
    active=counts>0
    return low+step*crossings[active]/counts[active,None],(np.cumsum(active)-1)[np.vstack(faces)]


def closed(field,low,high,step=.0235):
    for shift in range(8):
        points,quads=weave(field,np.asarray(low)-shift*step/8,high,step)
        a=quads.ravel()
        b=np.roll(quads,-1,axis=1).ravel()
        edges=np.minimum(a,b)*len(points)+np.maximum(a,b)
        if np.all(np.unique(edges,return_counts=True)[1]==2):
            break
    else:
        raise ValueError("A mesh boundary did not close")
    a,b=np.r_[a,b],np.r_[b,a]
    n=np.bincount(a)
    for _ in range(6):
        points=.5*points+.5*np.column_stack([np.bincount(a,points[b,i])/n for i in range(3)])
        grad=slope(field,points)
        points-=grad*(field(*points.T)/np.maximum((grad**2).sum(axis=1),1.e-8))[:,None]
    tri=np.vstack((quads[:,[0,1,2]],quads[:,[0,2,3]]))
    return points,tri


def normals(xyz,tri):
    a,b,c=xyz[tri].transpose((1,0,2))
    weighted=np.cross(b-a,c-a)
    assert np.all(np.linalg.norm(weighted,axis=1)>1e-12)
    data=np.zeros_like(xyz,dtype=np.float64)
    for j in tri.T: np.add.at(data,j,weighted)
    lengths=np.linalg.norm(data,axis=1)
    assert lengths.min()>1.e-12
    return data/lengths[:,None]


def skull(x,y,z,cheeks,crown,breadth=1):
    # Keep the surface at each eye socket compatible with the original rig.
    v=z/np.where(z>0,crown,.542)
    wide=1-.052*v+.013*np.exp(-((v+.21)/.43)**2)+cheeks*np.exp(-((v+.34)/.42)**2)
    centre=.031*v-.009*np.exp(-((v+.18)/.32)**2)
    q=(np.abs(x/(.669*breadth*wide))**2.25+np.abs((y-centre)/.592)**2.25)**(1/2.25)
    return ((q**2.16+np.abs(v)**2.27)**(1/2.21)-1)*.56


def snout(x,y,z,length,width):
    return .219*(np.sqrt((x/width)**2+((y+.535)/(length-.535))**2+((z+.247)/.187)**2)-1)


def shell(x,y,z,shape):
    cheeks,crown,breadth,length,width=shape
    head=skull(x,y,z,cheeks,crown,breadth)
    return union(head,snout(x,y,z,length,width),.093) if length else head


def surface_y(x,z,field):
    a,b=np.full_like(x,-1.19),np.zeros_like(x)
    for _ in range(23):
        mid=(a+b)*.5
        behind=field(x,mid,z)>0
        a=np.where(behind,mid,a)
        b=np.where(behind,b,mid)
    return .5*(a+b)


def prick(x,y,z,ear):
    # Round the outer rim and hollow the inside. The cup grows shallower
    # near the crown, so it never cuts through the skull.
    tip,top,base,point,flare,lean,bend=ear
    h=np.clip((z-.235)/(top-.235),0,1)
    centre=.31+(tip-.31)*h+lean*np.sin(h*math.pi)
    dx=x-centre
    turn=y-.02+.32*dx+bend*h
    r=base+(point-base)*h+4*flare*h*(1-h)
    s=dx-.31*turn
    depth=np.sqrt(s*s+(turn/.78)**2+(z-.235-h*(top-.235))**2)-r
    inner=.66*r-.72*s*s/r-.72*turn
    return depth-.005+.097*smooth(.36,.78,h)*smooth(.92,.69,h)*smooth(.14,-.06,turn)*smooth(.11,.27,inner)


def rabbit_ear(x,y,z,tip,sway,length):
    # A fleshy, tapered leaf with a coloured inner cup and a backward
    # sweep. Slightly different arcs keep the two sides from mirroring.
    up=(z-.293)/(length-.293)
    t=np.clip(up,0,1)
    centre=.247+(tip-.247)*t+sway*np.sin(t*math.pi)
    u=x-centre
    v=y-.007-.085*t+.039*np.sin(t*math.pi*1.1)+.27*u
    radius=.124-.018*t+.053*np.sin(t*math.pi*.96)
    hollow=.064*np.exp(-((u/.119)**2+((t-.63)/.322)**4))*smooth(.017,-.082,v)
    shape=np.sqrt(u*u+(v/.661)**2+(z-.293-t*(length-.293))**2)-radius+hollow
    trim=1-np.sqrt((u/(.69*radius))**2+((t-.603)/.392)**4)
    return shape,smooth(-.08,.11,trim)*smooth(-.018,-.073,v)


def lop(x,y,z):
    # The top of the drooping ear wraps outwards around the temple.
    u=np.clip((.466-z)/.832,0,1)
    centre=.471+.389*(1-(1-u)**3)-.065*u
    h=y+.045+.164*u
    d=x-centre-.215*h
    r=.139+.103*np.sin(u*2.544)
    return np.sqrt((d/.64)**2+h*h+(z-.466+u*.832)**2)-r


def bowl(x,y,z,ear,panda):
    """Rotated outer pinna and recessed cup. Return paint coordinates too."""
    ex,ez,span,tall,angle,sweep,lean=ear
    u=(x-ex)*np.cos(angle)-(z-ez)*np.sin(angle)
    w=((x-ex)*np.sin(angle)+(z-ez)*np.cos(angle))/tall
    v=y+sweep+.37*u+lean*w
    # A rounded triangle with a little fur on its rim for a red panda.
    # A raccoon's ears are circular, swept back and cupped more deeply.
    u=(u-.24*v)/(span*np.clip(1-(.26 if panda else .07)*w,.58,1.24))
    r=np.sqrt(u*u+w*w)
    d=(np.sqrt(u*u+w*w+(v/(.154 if panda else .137))**2)-1)*.166
    d+=.069*smooth(.07,-.104,v)*smooth(.852,.25,r)
    if panda:
        d+=.0075*smooth(.41,.75,r)*np.sin(13*w+4*u)*np.sin(11*u-5*w)
    return d,r,v,w


def lionhead(a,y,z):
    # Several gently overlapping locks follow the contour of the cheek
    # and turn back inwards under the chin.
    mane=ball(a-.583,y+.014,z+.058,(.236,.371,.40))
    for dx,dz,rx,rz,tilt in [
        (.506,.208,.276,.133,.63),(.586,.105,.256,.156,.38),(.647,-.022,.264,.142,.217),
        (.662,-.18,.227,.162,-.05),(.598,-.298,.221,.161,-.34),
        (.471,-.396,.221,.152,-.42),(.315,-.437,.213,.139,-.41)]:
        diff=a-dx
        d=ball(diff,y+.194,z-dz-tilt*diff,(rx,.27,rz))
        mane=union(mane,d,.066)
    forelock=ball(a-.101,y+.185,z-.514-.236*a,(.134,.205,.14))
    return union(mane,forelock,.041)


def bridge_head(x,y,z,shape,ear=None,tufts=0,rabbit=None,poodle=False,pug=False,silhouette=""):
    from playroom import STYLES, profile as playroom_profile
    if silhouette in STYLES:
        return playroom_profile(x,y,z,silhouette)
    if silhouette in ("axolotl","gecko","turtle"):
        from pond import profile
        return profile(x,y,z,silhouette)
    f=shell(x,y,z,shape)
    a=np.abs(x)
    if silhouette in ("ferret","squirrel","hamster","cavy"):
        from pocket import shell_field
        return shell_field(a,y,z,silhouette,ear,shape)
    if silhouette in ("tiger","lion","leopard"):
        if silhouette=="lion":
            from wildcats import mane
            f=mane(f,a,y,z)
        f=union(f,bowl(a,y,z,ear,False)[0],.049)
    elif silhouette in ("panda","raccoon","otter","tuft","skunk","bear"):
        f=union(f,bowl(a,y,z,ear,silhouette=="panda")[0],.067)
    elif ear:
        f=union(f,prick(a,y,z,ear),.122)
    if silhouette == "otter":
        # Paired whisker pads grow out of the muzzle, leaving a soft split
        # under the nose. Their outer contour reads even at cursor scale.
        f=union(f,ball(a-.132,y+.597,z+.251,(.195,.163,.155)),.064)
    if silhouette == "tuft":
        f=union(f,ball(a-.405,y+.286,z+.177,(.205,.268,.194)),.081)
        for i in range(3):
            lock=ball(a-.507-.033*i-.22*(z-.726),y+.045-.048*i,z-.733+.031*i,(.046,.053,.171-.027*i))
            f=union(f,lock,.039)
    if silhouette == "bear":
        # Continuous brow bridge and low, contrasting muzzle pad.
        f=union(f,ball(a,y+.593,z+.248,(.32,.187,.218)),.068)
    if silhouette=="collieRuff":
        f=union(f,lionhead(a,y,z),.098)
    if silhouette == "wire":
        # Broken edges along the planted beard and the two wiry brows.
        beard = ball(a-.152,y+.583,z+.332,(.207,.176,.163))
        brow = ball(a-.302,y+.476,z-.189-.10*(a-.26),(.163,.119,.057))
        f=union(union(f,beard,.056),brow,.049)
        f+=.012*smooth(.17,.56,-y)*smooth(.03,-.07,np.minimum(beard,brow))*np.sin(67*x+11*z)*np.cos(34*y-6*z)
    if tufts:
        for n in range(2):
            base=.608-.035*n
            h=z+.178+.113*n-(a-base)*(.28-.64*n)
            taper=np.clip(1-(a-base)*3.86,.16,1.65)
            puff=ball(a-base,y+.123,h,(tufts*(1.-.072*n),.235*taper,.109*taper))
            f=union(f,puff,.045)
    if rabbit:
        f=union(f,ball(a-.075,y+.537,z+.215,(.16,.138,.135)),.052)
        if silhouette=="mane":
            f=union(f,lionhead(a,y,z),.085)
        if rabbit=="lop":
            f=union(f,lop(a,y,z),.134)
        else:
            left,right,height=rabbit
            place=np.where(x>0,left,right)
            length=np.where(x>0,height,height-.045)
            d,_=rabbit_ear(a,y,z,place,np.where(x>0,.054,.028),length)
            f=union(f,d,.111)
    if poodle:
        # A scalloped topknot, smaller curls around the temples.
        for cx,cy,cz,rx,ry,rz in [
            (0,-.046,.56,.287,.377,.218),(.29,-.091,.49,.255,.31,.212),
            (.46,.063,.38,.205,.27,.189),(.17,.209,.491,.274,.285,.194),
            (0,-.352,.392,.176,.182,.163),(.252,-.32,.386,.167,.186,.15),
            (.425,-.259,.333,.143,.163,.137),(.477,.277,.228,.16,.195,.216)]:
            f=union(f,ball(a-cx,y-cy,z-cz,(rx,ry,rz)),.058)
        f+=.021*np.sin(26*x+.87)*np.sin(19*z+12*y)*np.cos(16*y)*smooth(.277,.43,z)
    if pug:
        front=smooth(-.36,-.56,y)
        for j in range(2):
            f+=.013*front*np.exp(-((z-.166-j*.087+.163*a-.045*np.cos(x*13))/.021)**2)
    return f


def sweep(rest,length,radii,fluff=0,steps=7,sides=24):
    # Parallel transport around the rest path avoids a twist at the hook.
    stations=rest[31:43,:3,3]
    last=stations[-1]+rest[42,:3,1]*.172
    path=np.vstack([stations,last])
    def middle(t):
        i=int(np.clip(np.floor(t),0,11))
        return path[i]+(t-i)*(path[i+1]-path[i])
    head,tip=radii[0],radii[-1]
    rows=[(-head*np.cos(a)/.172,head*np.sin(a)) for a in np.linspace(0,np.pi*.5,6)[:-1]]
    rows.extend((t,np.interp(t,np.linspace(0,length,len(radii)),radii)) for t in np.linspace(0,length,1+int(length*steps)))
    rows.extend((length+tip*np.sin(a)/.172,tip*np.cos(a)) for a in np.linspace(0,np.pi*.5,8)[1:])
    side=np.array([1.,0.,0.])
    angle=np.arange(sides)*math.tau/sides
    points,tri,weight,dist=[],[],[],[]
    for k,(t,r) in enumerate(rows):
        c=middle(t)
        v=middle(t+.24)-middle(t-.24)
        v/=np.linalg.norm(v)
        side-=np.dot(side,v)*v
        side/=np.linalg.norm(side)
        across=np.cross(v,side)
        taper=smooth(.05,.32,t/length)*smooth(1.,.78,t/length)
        coat=r*(1+fluff*taper*(np.cos(5*angle+t*.59)+.57*np.sin(3*angle)))
        row=c+coat[:,None]*(np.cos(angle)[:,None]*side+np.sin(angle)[:,None]*across)
        rings=np.arange(sides)+len(points)
        if k in (0,len(rows)-1):
            row=[c];rings[:]=len(points)
        points.extend(row)
        bone=np.clip(t-.5,0,min(11,math.ceil(length)-1))
        weight.extend([bone]*len(row))
        dist.extend([np.clip(t/(length+tip/.172),0,1)]*len(row))
        if k:
            for j in range(sides):
                q=(j+1)%sides
                if previous[q]!=previous[j]: tri.append([previous[j],previous[q],rings[q]])
                if rings[q]!=rings[j]: tri.append([previous[j],rings[q],rings[j]])
        previous=rings
    return np.array(points),np.array(tri),np.array(weight),np.array(dist)
