"""Make six original living room objects. Use a fresh Blender background process.
All solids are explicit indexed rings. The two planes sandwich a live skinned pet.
Arguments after -- : FRESH_DIRECTORY clay|review|export [edge=512].
"""
import sys, bpy, math, random, json
from math import pi, sin, cos, sqrt
from pathlib import Path
from collections import Counter

out=Path(sys.argv[sys.argv.index("--")+1]).resolve()
stage=sys.argv[sys.argv.index("--")+2]
edge=int(sys.argv[-1]) if sys.argv[-1].isdigit() else 512
out.mkdir(parents=True,exist_ok=False)
assert stage in ('clay','review','export')
scene=bpy.context.scene
# Never operate on the artist’s open session. The runner supplies factory startup.
for obj in list(scene.objects):
    bpy.data.objects.remove(obj,do_unlink=True)
materials={}
pieces=[]
counts=Counter()
def linear(n):
    return tuple((((n>>b)&255)/255)**2.2 for b in [16,8,0])+(1.,)
def make(name,data):
    v=bpy.data.objects.new(name,data)
    scene.collection.objects.link(v)
    return v
def issue(label,vertices,faces,color,hard=False):
    key=0xDCD2CB if stage=='clay' else color
    if key not in materials:
        finish=bpy.data.materials.new('Enamel %06x'%key)
        finish.diffuse_color=linear(key)
        finish.roughness=.28 if color in (0x2F94A6,0xF7A84A) else .68
        finish.metallic=.21 if color==0xE79633 else 0
        shader=next(n for n in finish.node_tree.nodes if n.name=='Principled BSDF')
        sockets={sock.name:sock for sock in shader.inputs}
        sockets['Base Color'].default_value=linear(key)
        sockets['Roughness'].default_value=finish.roughness
        sockets['Metallic'].default_value=finish.metallic
        materials[key]=finish
    # Every closed tube needs exactly two oriented faces at each edge.
    adjacency=Counter()
    for poly in faces:
        for a,b in zip(poly,poly[1:]+poly[:1]):
            assert a!=b
            adjacency[(a,b)]+=1
    assert all(adjacency[(b,a)]==1==n for (a,b),n in adjacency.items()),label
    assert len(set(vertices))==len(vertices),label
    name='%02d.%s.%s'%(number,'F' if front else 'B',label)
    m=bpy.data.meshes.new(name)
    m.from_pydata(vertices,[],faces)
    assert not m.validate(verbose=True),name
    m.materials.append(materials[key])
    for f in m.polygons:
        f.use_smooth=not hard
    v=make(name,m)
    v.location=offset
    pieces.append((number,front,v))
    counts[number]+=len(faces)
def tr(p,origin,rot):
    x,y,z=p
    a,b,c=rot
    y,z=y*cos(a)-z*sin(a),z*cos(a)+y*sin(a)
    x,z=x*cos(b)+z*sin(b),z*cos(b)-x*sin(b)
    return (origin[0]+x*cos(c)-y*sin(c),origin[1]+y*cos(c)+x*sin(c),origin[2]+z)
def sp(x,n):
    return math.copysign(abs(x)**n,x)
def loft(name,rings,color,closed=False,hard=False):
    nv=len(rings[0]);nr=len(rings)
    assert all(len(r)==nv for r in rings)
    polys=[]
    for j in range(nr if closed else nr-1):
        for i in range(nv):
            a=i+j*nv;b=(i+1)%nv+j*nv
            polys.append([a,b,(b+nv)%(nv*nr),(a+nv)%(nv*nr)])
    if not closed:
        polys += [list(reversed(range(nv))),list(range(nv*(nr-1),nv*nr))]
    issue(name,[v for r in rings for v in r],polys,color,hard)
def lathe(name,p,rows,col,n=48,r=(0,0,0),exp=1.,closed=False):
    rings=[]
    for z,x,y in rows:
        rings.append([tr((x*sp(cos(a),exp),y*sp(sin(a),exp),z),p,r) for a in (2*pi*i/n for i in range(n))])
    loft(name,rings,col,closed)
def orb(name,p,radii,col,r=(0,0,0),n=24,shape=1):
    x,y,z=radii
    lathe(name,p,[(z*sp(sin(t),shape),x*sp(cos(t),shape),y*sp(cos(t),shape))
        for t in ((i/n*2-.5)*(pi-.024) for i in range(n//2+1))],col,n,r,shape)
def pad(name,p,size,col,bevel=.012,r=(0,0,0),exp=.18):
    x,y,z=(v/2 for v in size);b=min(bevel,x*.82,y*.82,z*.87)
    rows=[]
    for a in range(10):
        q=a*pi/18
        rows.append((-z+b-b*cos(q),x-b+b*sin(q),y-b+b*sin(q)))
    rows+= [(-a,b,c) for a,b,c in reversed(rows)]
    lathe(name,p,rows,col,48,r,exp)
def drum(name,p,rad,h,col,r=(0,0,0),b=.012):
    pad(name,p,(rad*2,rad*2,h),col,b,r,1)
def ring(name,p,x,y,z,thickness,col,rot=(0,0,0),start=0,end=2*pi,inv=0):
    rows=[]
    closed=abs((end-start)-2*pi)<.0001
    for i in range(72 if closed else 73):
        a=start+(end-start)*i/72
        # Cross-section first along circumference, then the outward normal.
        rows.append([tr(((x+thickness*cos(q))*cos(a),(y+thickness*cos(q))*sin(a),
                         z*sin(q)+inv*sin(a)),p,rot)
            for q in (-j*pi/10 for j in range(20))])
    loft(name,rows,col,closed)
def star(name,p,radius,col,rot=(pi/2,0,0)):
    rows=[]
    for z,k in [(-.005,.79),(-.003,.97),(0,1),(.004,.97),(.007,.78)]:
        rows.append([tr((k*radius*(.52 if i%2 else 1)*cos(t),k*radius*(.52 if i%2 else 1)*sin(t),z),p,rot)
            for i,t in enumerate([pi/2+i*pi/5 for i in range(10)])])
    loft(name,rows,col)
cream=0xFFF1CF
rose=0xE16B5F
berry=0xAB4854
teal=0x2F94A6
jade=0x24646E
honey=0xF7A84A
gold=0xE79633
sky=0x74CFC0
oak=0xBC6B36
cocoa=0x633E39
def paw(pos,r,ink):
    x,y,z=pos
    orb("Paw pad",(x,y,z),(r*.49,.006,r*.36),ink)
    for a in [-1,0,1]:
        orb("Toe print",(x+a*r*.48,y,z+r*(.67-.16*abs(a))),(r*.174,.005,r*.201),ink)
def model(i):
    global number,front,offset
    number=i;front=False
    offset=(((i-1)%3-1)*1.05,(.79 if i<=3 else -.79),(.44 if i<=3 else 0))
    if i==1:
        orb("Quilted velvet",(0,0,.058),(.37,.268,.071),berry,shape=.80)
        orb("Cloud pillow",(0,0,.107),(.34,.244,.07),cream,shape=.81)
        for f in [False,True]:
            front=f;a=pi if f else 0
            ring("Blush bolster",(0,0,.135),.328,.225,.097,.077,rose,start=a,end=a+pi,inv=.045)
            ring("Cream piping",(0,0,.139),.404,.301,.006,.007,cream,start=a,end=a+pi,inv=.045)
        orb("Label",(0,-.302,.094),(.054,.014,.044),honey,shape=.47)
        star("Star",(0,-.317,.094),.032,cream)
    elif i==2:
        pad("Rounded base",(0,0,.033),(.57,.402,.064),jade,.022,exp=.48)
        pad("Fleece base",(0,0,.067),(.568,.398,.038),sky,.018,exp=.48)
        drum("Pole",(-.067,.018,.337),.096,.54,0xBF824E)
        for j in range(24):
            ring("Sisal coil",(-.067,.018,.118+j*.019),.095,.095,.012,.010,0xE9B475 if j%3 else 0xDF9D5A)
        drum("Foot",(-.067,.018,.102),.119,.06,teal)
        pad("Top perch",(0,.012,.616),(.496,.338,.102),teal,.049,exp=.58)
        ring("Piping",(0,.012,.627),.239,.16,.006,.008,cream)
        drum("Cord",(.181,-.069,.483),.006,.21,cream)
        orb("Pompom",(.181,-.069,.342),(.068,.068,.066),rose)
        front=True
        orb("Base medal",(0,-.200,.049),(.042,.006,.03),gold,shape=.63)
        star("Medal",(0,-.209,.051),.021,cream)
    elif i==3:
        drum("Bowl foot",(0,0,.022),.213,.042,jade,b=.015)
        lathe("Stoneware",(0,0,0),[(.017,.199,.199),(.024,.224,.224),(.042,.235,.235),
             (.063,.237,.237),(.152,.210,.210),(.176,.210,.210),(.183,.198,.198),
             (.173,.189,.189),(.085,.171,.171),(.076,.156,.156)],teal)
        drum("Food",(0,0,.137),.184,.03,0x985038);ring("Inner lip",(0,0,.17),.205,.205,.016,.016,cream,start=0,end=pi)
        rng=random.Random(8603)
        for n,r,z in [(12,.144,.164),(9,.099,.196),(5,.049,.218),(1,.003,.230)]:
            for j in range(n):
                t=j*2*pi/n+z*10
                orb("Crunch",(r*cos(t),r*sin(t),z+rng.uniform(-.008,.011)),(.035,.031,.025),
                    rng.choice([0xBA6733,0xE99B50,0xAD562C]),(.06,.27,t),shape=.64)
        front=True
        ring("Ivory lip",(0,0,.17),.205,.205,.016,.016,cream,start=pi,end=pi*2)
        paw((.043,-.228,.077),.054,cream)
    elif i==4:
        # Ribbed tunnel, skewed mouth and a soft interior.
        r=(0,pi/2,.59)
        lathe("Lining",(0,0,.206),[(-.32,.186,.186),(-.32,.207,.207),(.32,.207,.207),(.32,.186,.186)],jade,48,r,1,True)
        front=True
        for n in range(9):
            x=-.292+n*.073
            p=(x*cos(.59),x*sin(.59),.206)
            ring("Quilt fold",p,.207,.207,.047,.019,teal if n%2 else sky,r)
        for sign in (-1,1):
            x=.328*sign
            ring("Tubular hem",(x*cos(.59),x*sin(.59),.206),.203,.203,.029,.027,honey,r)
        star("Badge",(.127,-.188,.216),.062,cream,(pi/2,0,.59))
    else:
        craft=i==6
        c=0xDE995D if craft else 0x517BA6
        trim=0xF2BB76 if craft else 0x78B6CE
        dark=0x98502A if craft else 0x2B536D
        w=.562 if craft else .51
        h=.269 if craft else .195
        pad("Bottom",(0,0,.022),(w,.38,.044),dark)
        pad("Backboard",(0,.178,h/2),(w,.03,h),c)
        for sign in (-1,1):
            pad("Side",(sign*(w/2-.015),0,h/2),(.03,.36,h),dark)
        if craft:
            pad("Back flap",(0,.249,h+.056),(w,.18,.016),c,.005,(.71,0,0))
            for sign in (-1,1):
                pad("Folded flap",(sign*(w/2+.078),.0,h-.029),(.18,.338,.017),trim,.008,(0,sign*.39,0))
        else:
            orb("Striped ball",(-.126,.045,.218),(.109,.109,.109),rose)
            ring("Ball stripe",(-.126,.045,.218),.107,.107,.019,.005,cream,(.9,.1,.5))
            orb("Duck",(.084,-.014,.207),(.092,.068,.069),honey)
            orb("Duckling",(.033,-.048,.288),(.065,.063,.065),0xFFBD42)
            orb("Beak",(-.005,-.099,.27),(.041,.046,.018),0xE76B2D)
            orb("Eye",(.049,-.108,.304),(.011,.011,.011),cocoa);orb("Other eye",(-.028,-.042,.304),(.011,.011,.011),cocoa)
            orb("Ball",(.152,.074,.288),(.075,.075,.077),sky)
        front=True
        pad("Front",(0,-.178,h/2),(w,.033,h),c,.01)
        if craft:
            pad("Open flap",(0,-.249,h-.047),(w,.176,.014),trim,.006,(-.575,0,0))
            pad("Packing tape",(0,-.197,.057),(.072,.007,.11),0xC28448,.003)
            paw((-.144,-.198,.107),.046,cocoa)
            for j in (0,1):
                pad("Mail stripes",(.163,-.197,.078+j*.025),(.119,.005,.008),cocoa,.002)
        else:
            pad("Top binding",(0,-.182,h),(.547,.05,.034),trim)
            star("Star",(0,-.198,.103),.061,cream)
            for sign in (-1,1):
                orb("Plugs",(sign*.209,-.201,.102),(.014,.008,.014),honey)
for i in range(1,7):model(i)
print('Furniture geometric validation',dict(counts),len(pieces),'closed solids',flush=True)
render=scene.render
render.engine='BLENDER_EEVEE'
render.threads_mode='FIXED'
render.threads=3
render.resolution_x=edge
render.resolution_y=edge
render.resolution_percentage=100
render.film_transparent=True
render.image_settings.file_format='PNG'
render.image_settings.color_mode='RGBA'
render.use_stamp=False
cam=bpy.data.cameras.new('Miniatures')
cam.type='ORTHO'
camera=make('Studio',cam)
scene.camera=camera
def view(angle,span,center):
    altitude=20*pi/180
    camera.location=tuple(u+v*8 for u,v in zip(center,(sin(angle)*cos(altitude),-cos(angle)*cos(altitude),sin(altitude))))
    camera.rotation_euler=(pi/2-altitude,0,angle)
    cam.ortho_scale=span
for label,pos,power,radius in [('Key',(-1.8,-3.2,4.5),920,1.9),('Fill',(2.8,-1.8,1.9),345,1.5),('Rim',(-.75,2.75,2.6),650,1.1)]:
    sun=bpy.data.lights.new(label,'POINT')
    sun.energy=power
    sun.shadow_soft_size=radius
    make(label,sun).location=pos
def capture(path):
    render.filepath=str(out/(path+'.png'))
    bpy.ops.render.render(write_still=True)
def show(i):
    for k,f,v in pieces:
        v.hide_render=k!=i
        v.location=(0,0,0)
if stage=='export':
    view(.08,3.3,(0,0,.575))
    f=out/'Living.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(f),check_existing=False)
    for i in range(1,7):
        show(i)
        view(.135,1,(0,0,.266))
        for foreground in (False,True):
            for k,layer,obj in pieces:
                obj.hide_render=(k!=i or layer!=foreground)
            capture(str(i)+('-front' if foreground else '-back'))
    bpy.ops.wm.open_mainfile(filepath=str(f),load_ui=False,use_scripts=False)
    scene=bpy.context.scene
    assert len(scene.objects)==len(pieces)+4
    print('Opened',len(scene.objects),'objects. Dimensions',[(v.name,tuple(round(x,3) for x in v.dimensions)) for v in scene.objects][:6])
else:
    for i in range(1,7):
        show(i)
        for j,a in enumerate([.135] if stage=='clay' else [.135,-.83,1.65]):
            view(a,1,(0,0,.266))
            capture('%s-%s'%(i,j))
