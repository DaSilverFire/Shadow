"""Handmade sunroom and window seat. The window aperture is open geometry."""
from kit import *
from math import atan2, hypot

def loop(x,y,z,a,b,n=96):
    return [(x+a*cos(i*2*pi/n),y+b*sin(i*2*pi/n),z) for i in range(n)]

def rug(front,night):
    # Bound linen oval with two rows of stitched braid and paw medallions.
    a,b=(4.56,3.72) if front else (5.3,4.14)
    x,y=0,.12 if front else -.08
    body=0xA75261 if night else 0xDA7656
    inner=0xCC6F7D if night else 0xF09458
    trim=0xFFCB86 if night else 0xFFEAC2
    d=cone("Linen pile",(x,y,.04),a,a,.08,body,.033,sides=144)
    d.scale.y=b/a
    for s,c,z in ((.96,trim,.083),(.937,body,.089),(.82,inner,.096)):
        d=cone("Woven field",(x,y,z),a*s,a*s,.008,c,.002,sides=144)
        d.scale.y=b/a
    for s in (.992,.84):
        rope('Rolled binding',loop(x,y,.09,a*s,b*s,140),.033,body,True)
    for i in range(92):
        t=i*2*pi/92
        ball("Running stitch",(a*.894*cos(t),y+b*.894*sin(t),.112),(.092,.032,.017),trim,(0,0,atan2(b*cos(t),-a*sin(t))))
    for side in (-1,1):
        cx=a*.699*side
        cy=y-.55
        ball("Paw applique",(cx,cy,.114),(.203,.218,.014),trim)
        for i in (-1,0,1):
            ball("Paw applique",(cx+i*.207,cy+.38-.12*abs(i),.115),(.086,.133,.015),trim,(0,0,-i*.33))

def plant(x,y,z,k,seed=1):
    rng=random.Random(seed)
    c=[0xF28455,0xE6B152,0x58A0A6,0xD36E62][seed%4]
    cone("Stoneware pot",(x,y,z+.31*k),.33*k,.46*k,.62*k,c,.055*k)
    cone("Ceramic lip",(x,y,z+.61*k),.48*k,.48*k,.125*k,c,.04*k)
    cone("Potting soil",(x,y,z+.675*k),.414*k,.414*k,.025*k,0x4B2A31)
    rope("Painted rim",loop(x,y,z+.467*k,.438*k,.438*k),.021*k,0xFFF3D7,True)
    for i in range(12):
        az=2*pi*i/12
        t=rng.uniform(.28,1.12)
        length=rng.uniform(.61,1.07)*k
        off=.47*length*sin(t)
        ball("Rubber plant",(x+off*cos(az),y+off*sin(az),z+.68*k+length*.52*cos(t)),
            (.101*k,.174*k,length*.57),rng.choice([0x4AB89C,0x3D9888,0x85B260,0x62BB89]),(0,t,az))

def books(x,y,z,k):
    for j,c in enumerate([0x448882,0xEFAD4B,0xCD5558]):
        length=(1.46-.10*j)*k
        center=x+k*(.082 if j==1 else -.015)
        dz=z+(.108+j*.226)*k
        for h in (-1,1):
            box("Book cover",(center,y,dz+h*.087*k),(length,.83*k,.048*k),c,.02*k)
        box("Ivory pages",(center,y,dz),(length-.062*k,.79*k,.149*k),0xFFEECC,.035*k)
        box("Book spine",(center-.47*length,y,dz),(.105*k,.8*k,.189*k),c,.042*k)
    plant(x+.08,y,z+.682*k,k*.70,6)

def frame(x,y,z):
    box("Oak frame",(x,y,z),(1.58,.125,1.79),0x88442E,.09)
    box("Gold edge",(x,y-.07,z),(1.46,.07,1.67),0xF2B35A,.051)
    box("Evening print",(x,y-.12,z),(1.26,.06,1.47),0x455282,.026)
    ball('Moon',(x+.265,y-.172,z+.415),(.206,.023,.206),glow(0xFFCE70,.64))
    ball('Inky shoulders',(x,y-.20,z-.447),(.315,.06,.276),0x231B31)
    ball('Inky head',(x,y-.234,z-.048),(.43,.09,.383),0x181426)
    for s in (-1,1):
        cone("Little ears",(x+s*.287,y-.24,z+.232),.15,.018,.363,0x181426,.026,(0,s*.21,0))
        ball("Golden eyes",(x+s*.155,y-.321,z-.011),(.066,.024,.075),glow(0xFFCE43,.68))
    for i,j in [(-.423,.432),(-.28,.512),(.451,-.434),(-.475,-.27)]:
        ball('Stars',(x+i,y-.2,z+j),(.031,.016,.031),glow(0xFFDE99,1.05))

def clock(x,y,z):
    for dy,r,c in [(0,.51,0x884533),(-.13,.455,0xF7AD51),(-.17,.409,0xFFE4B9)]:
        cone("Mantel clock",(x,y+dy,z),r,r,.127,c,.036,(pi/2,0,0))
    for t in range(12):
        a=t*pi/6
        ball("Hour",(x+.34*sin(a),y-.244,z+.34*cos(a)),(.025,.02,.026),0x754637)
    rope("Ten past ten",[(x-.174,y-.27,z+.12),(x,y-.27,z),(x+.20,y-.27,z+.198)],.023,0x674533)
    ball("Clock pin",(x,y-.284,z),(.041,.025,.041),0xEF7543)

def shelf(x,y,z):
    box("Pine bookshelf",(x,y,z),(3.56,.85,.18),0xA75E36,.06)
    for sign in (-1,1):
        box("Brass bracket",(x+sign*1.25,y+.17,z-.20),(.112,.18,.38),0xDF9838,.045)
    plant(x+1.16,y,z+.099,.695,2)
    clock(x+.15,y,z+.593)
    for j,col in enumerate([0x477F7D,0xCD595D,0xEDAD43,0x416389]):
        h=[.82,1.05,.91,.79][j]
        a=x-1.42+.243*j
        box("Bound journal",(a,y,z+.095+h/2),(.229,.56,h),col,.03)
        for t in (.13,.71):
            box("Gilt title",(a,y-.284,z+.1+t*h),(.165,.02,.034),0xFFE7A5,.01)

def arch(x,y,night,opening):
    # Wall stops exactly at the inset arched aperture, including behind the frames.
    wall=0x796083 if night else 0xFFD39F
    linen=0x826789 if night else 0xFFDFB2
    rail=0x814431
    trim=0xDD985D
    cream=0xFFE8B0
    window=3.22
    for start,end in [(-23,x-window),(x+window,23)]:
        box("Wallpaper",((start+end)/2,y+.15,4.95),(end-start,.30,10),wall)
        for i in range(-38,39):
            u=i*.64
            if start+.159<u<end-.159:
                box("Woven stripe",(u,y-.012,4.9),(.29,.018,10),linen)
    box("Wall beneath sill",(x,y+.15,.27),(2*window,.3,.54),wall)
    points=[(x+window*cos(i*pi/64),y,3.04+1.375*sin(i*pi/64)) for i in range(65)]
    verts=[p for u,v,z in points for p in [(u,v,z),(u,v,10)]]
    face("Crown above window",verts,[(i,i+1,i+3,i+2) for i in range(0,len(verts)-2,2)],wall)
    for h,c,w,d in ((.16,rail,.32,.12),(.32,trim,.105,.16),(.385,cream,.06,.19)):
        box('Skirting board',(0,y-d,h),(42,.19,w),c,.025)
    for k,dy,b,c in [(0,.035,.19,rail),(-.022,.186,.119,trim),(-.133,.193,.041,cream)]:
        arc=[(x+(window+k)*cos(i*pi/64),y-dy,3.04+(1.375+k)*sin(i*pi/64)) for i in range(65)]
        rope("Steam bent oak",[(x+window+k,y-dy,.48)]+arc+[(x-window-k,y-dy,.48)],b,c)
    for i in (-1,1):
        box("Window post",(x+1.42*i,y-.08,2.305),(.116,.185,3.92),trim,.044)
    box("Cross rail",(x,y-.1,2.10),(6.35,.186,.113),trim,.037)
    box('Window stool',(x,y-.28,.552),(7.03,.88,.21),rail,.082)
    box('Sill',(x,y-.3,.652),(7.14,.95,.129),cream,.058)
    fabric=0xB45272 if night else 0xDE6745
    for side in (-1,1):
        # Two-sided waved drapes, narrowing to a brass band.
        verts=[]
        for i in range(37):
            t=i/36
            for j in range(45):
                u=j/44
                wave=sin(2*pi*4*u+.48)
                width=.36+.60*(abs((t-.33)/.67)**.80)+.27*max(0,1-3*t)
                px=x+side*(3.115+width*(u-.58)-.194*t)
                py=y-.5+.125*wave-.16*sin(t*pi)
                pz=.82+t*3.17+.08*cos(u*8*pi)*(1-t)**3+.285*(1-u)*t
                verts.append((px,py,pz))
        fs=[(a,a+1,a+46,a+45) for a in range(36*45) if a%45!=44]
        cloth=face("Pleated cotton",verts,fs,fabric,smooth=True)
        cloth.modifiers.new('Woven thickness','SOLIDIFY').thickness=.035
        ball('Tieback',(x+side*3.04,y-.63,1.875),(.31,.32,.092),cream)
        rope("Tassel string",[(x+side*2.91,y-.84,1.88),(x+side*2.79,y-.84,1.6)],.025,cream)
        cone("Tassel",(x+side*2.79,y-.84,1.54),.105,.045,.185,0xE8AC45,.023)
    if not opening:
        for i in range(18):
            sx=x+(-3.5+7*i/17)
            z=.77+.212*sin(i*2.45)
            cone("Hillside pine",(sx,10.174,z+.346),.397,.024,1.984+.32*cos(i),0x254168 if night else 0x3B9B69,.025)
        for s in (-1,1):
            ball('View · meadow',(x+2*s,10.66,0),(3.13,1.53,1.18),0x53739E if night else 0x91CF71)
        box("Blue sky",(x,14,1),(15,.15,12),glow(0x233773,.45) if night else glow(0x87D0F2,.83))
        ball('Sun or moon',(x+.626,11,1.79),(.45,.45,.45),glow(0xFFF1AD,2.2))
        for i in (-1,0,1):
            a=x-.29+i*1.89
            q=.84 if i==0 else .6
            box("Mini cottage",(a,9.18,.774),(.844,.68,q+.433),0xED8659,.056)
            cone("Cottage roof",(a,9.18,1.02+.5*q+.266),.772,.035,.689,0x783F47,.024,(0,0,pi/4),4)
            for dx in (-.207,.207):
                box("Cottage light",(a+dx,8.822,1.017),(.196,.054,.241),glow(0xFFCD65,2 if night else .29),.017)
            box("Village door",(a,8.817,.611),(.20,.06,.485),0x794437,.042)
            for j in range(4):
                ball("Village shrub",(a-.44+.28*j,8.36,.325),(.285,.218,.184+.06*cos(j)),0x2A4759 if night else 0x55955C)

def fairy(x,y,night):
    def cord(t):
        return (x+t,y-1.1,4.23+.50*cos(.638*t)+.028*t)
    rope("Café lights",[cord(i*.05) for i in range(-136,137)],.023,0x874838)
    for i in range(-10,11):
        u,v,z=cord(i*.641)
        box("Socket",(u,v,z-.066),(.083,.084,.14),0x9F5932,.025)
        ball("Porcelain bulb",(u,v,z-.18),(.083,.084,.105),glow(0xFFD77E,4 if night else .87))
        if night and i%3==0:
            lamp('Bulb pool',(u,v+.15,z-.18),0xFFA948,23,.34)

def stage(night,front):
    rng=random.Random(4415)
    floor=[0x9C695D,0xAA7863,0xAB766A,0x996257] if night else [0xE3A875,0xDFA374,0xD59561,0xEDB482]
    for j in range(17):
        for i in range(-4,5):
            box('Maple floorboard',(5.4*i+j%3*1.8-1.8,7.079-j*.99,-.118),
                (5.399,.989,.236),rng.choice(floor),.027)
    arch(0 if front else -2.89,7.6,night,front)
    fairy(0 if front else -2.89,7.6,night)
    rug(front,night)
    if front:
        plant(4.20,5.4,0,1.47,4)
        books(-4.09,5.61,0,1.31)
        frame(-5.91,7.54,1.988)
        shelf(6,7.14,2.47)
    else:
        frame(1.44,7.54,2.27)
        shelf(4.53,7.14,2.12)
        plant(6.71,5.75,0,1.35,2)
        books(-6.75,5.46,0,1.34)
        shelf(-10.57,7.14,2.56)
        frame(11.18,7.54,2.85)
        for sign in (-1,1):
            plant(sign*13.62,5.91,0,1.84,8)
            plant(sign*14.9,5.73,0,1.28,2)
    # A pair of softly stacked cushions near the side of the room.
        for i,col in enumerate([0x4B9989,0xFFC151]):
            box("Quilted floor cushion",(9.24+.16*i,5.4,.26+.435*i),(2.12-.16*i,1.43,.516),col,.254,(.02,-.015,.16-.41*i))
        ball('Yarn basket',( -8.66,5.336,.461),(.815,.61,.462),0xD99958)
        rope('Basket rim',loop(-8.66,5.333,.657,.785,.579),.078,0xEFAE6F,True)
        for i,col in enumerate([0xDC5B51,0xFFCD4D,0x52A89B]):
            ball('Wool',(-9.04+.354*i,5.275+.31*(i%2),.822+.12*(i%2)),(.332,)*3,col)
    if night:
        lamp("Hearthlight",(-4,3.3,3.8),0xFF9D4F,311,1.68)
        lamp("Honey lamplight",(4.83,5,2.85),0xFF9F46,198,1.01)
    else:
        lamp("Warm window",(-3,7.13,3.56),0xFFE6AE,515,2.05,(1,.7,0))
