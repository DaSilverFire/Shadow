"""The orchard. Warm apple wood, blossom clouds and a clearing for the games."""
from math import sqrt
from kit import *


def _rows(points, polygons, rings, n, at):
    """Closed ring strips for fruit and for the five curled petals of a bloom."""
    start = len(points)
    for i, (radius, height) in enumerate(rings):
        a = start + i * n
        for j in range(n):
            angle = j * 2 * pi / n
            points.append(at(radius * cos(angle), radius * sin(angle), height))
            if i:
                k = (j + 1) % n
                polygons.append((a - n + j, a - n + k, a + k, a + j))
    polygons.extend([tuple(reversed(range(start, start + n))), tuple(range(a, a + n))])


def apple(x, y, z, r, red, side):
    profile = [(.18,-.82),(.43,-.91),(.65,-.82),(.86,-.57),(.97,-.21),
               (1,.15),(.95,.47),(.79,.72),(.58,.84),(.37,.85),(.22,.77),(.11,.60)]
    v, f = [], []
    _rows(v, f, profile, 22, lambda u,b,h: (x+r*u, y+r*b, z+r*h))
    face("Honeycrisp", v, f, water(red), smooth=True)
    rope("Fruit stalk", [(x,y,z+.53*r), (x+.28*r*side,y,z+1.33*r)], .088*r, 0x70422F)
    ball("Apple leaf", (x+.60*r*side,y-.06*r,z+1.12*r), (.58*r,.31*r,.14*r),
         0xB1D653, (radians(36),-.36*side,.12*side))


def flower(x, y, z, r, color, pollen, tilt, turn):
    # Each blossom is one editable petal mesh. Each petal curves towards the pollen.
    v, f = [], []
    st, ct, sa, ca = sin(turn), cos(turn), sin(tilt), cos(tilt)
    def local(a, b, h):
        return x+a*ct-b*st*sa+h*st*ca, y+a*st+b*ct*sa-h*ct*ca, z+b*ca+h*sa
    profile = [(cos(j*pi/10),sin(j*pi/10)) for j in range(-4,5)]
    for k in range(5):
        az = 2*pi*k/5 + .22 + turn
        u, w = cos(az), sin(az)
        def petal(a, b, h):
            front, side = r*(.56+.50*a), r*.33*b
            return local(front*u-side*w, front*w+side*u, r*(h*.19+.09*a*a))
        _rows(v, f, profile, 12, petal)
    face("Five petals", v, f, color, smooth=True)
    ball("Pollen", local(0,0,.13*r), (r*.36,r*.36,r*.28), pollen, (tilt-pi/2,0,turn))


def canopy(x, y, scale, pink, main, night):
    # Big soft clumps make up the silhouette. Fruit and blossoms are attached to
    # their actual front surface to prevent them hovering or sinking into a branch.
    foliage = [(0,.05,3.32,1.39,0),(-1.04,.06,3.16,1.02,0),(.89,.12,3.31,1.16,1),
               (-.66,.08,3.97,1.12,2),(.49,.18,4.22,1.01,2),(-.11,-.33,3.65,1.03,1),
               (.88,-.26,3.03,.73,0),(-.88,-.49,3.04,.71,1),(.1,-.49,2.79,.66,0)]
    if pink:
        palette = (0xD46A85,0xF88F9C,0xFFB0AD)
    else:
        palette = (0x508953,0x7EB44C,0xA6CB62)
    sign = -1 if pink else 1
    def point(dx, dy, h):
        return x+dx*scale*sign, y+dy*scale, h*scale
    for a,b,h,r,k in foliage:
        ball("Plum blossom" if pink else "Orchard crown", point(a,b,h), (r*scale,)*3, palette[k])
    cone("Orchard trunk", point(0,0,1.21),.35*scale,.195*scale,2.56*scale,0x995738,.09*scale)
    for direction in [-1,1]:
        rope("Apple wood", [point(.08*direction,0,1.27),point(.38*direction,.03,1.78),
            point(.77*direction,0,2.02),point(1.15*direction,-.04,2.78)],.145*scale,0x995738)
    if main:
        for side in [-1,1]:
            ball("Root",point(.27*side,-.04,.045),(.38*scale,.24*scale,.15*scale),0x995738,(0,side*.25,0))
    s, c = sin(radians(20)), cos(radians(20))
    def attach(a, u, depth):
        hit = []
        for dx,dy,h,r,_ in foliage:
            d = r*r - (a-dx)**2 - (u-(dy*s+h*c))**2
            if d >= 0:
                hit.append(-dy*c+h*s+sqrt(d))
        t = max(hit)+depth
        return point(a,u*s-t*c,u*c+t*s)
    spots = [(-1.42,3.07,.19),(-.38,3.51,.22),(.85,2.65,.21),(.63,4.14,.185),
             (-.91,4.05,.18),(-.58,2.53,.195),(1.58,3.33,.205),(.26,3.04,.135)]
    if pink:
        spots += [(-1.15,2.82,.12),(-.74,3.69,.14),(.98,3.97,.11),(1.32,3.52,.12),
                  (.23,2.32,.11),(-1.64,3.42,.13),(-1.20,3.87,.12)]
    for i,(a,u,r) in enumerate(spots if main else spots[:6]):
        if pink:
            flower(*attach(a,u,.03), r*scale, 0xFFF1DA if i%3 else 0xFFD4CF, 0xFFA04E,.42+.25*sin(i),.4*cos(i))
        else:
            apple(*attach(a,u,.088),r*scale,(0xF34D3D,0xDF3443,0xFB7644)[i%3],1 if i%2 else -1)
    if main and pink:
        # A little rope swing. The branch runs behind the canopy and the seat
        # hangs in the opening between the blossom tree and the central lawn.
        rope("Swing bough",[(x,y,1.59),(x+.62,y,2.34),(x+1.4,y-.22,2.6),
                            (x+2.24,y-.24,2.55),(x+2.53,y-.18,2.86)],.135,0x955135)
        for dx in [1.17,2.08]:
            rope("Braided flax",[(x+dx,y-.26,2.62),(x+dx,y-.28,.66)],.042,0xF5B663)
            for h in [.62,2.49]:
                ball("Rope knot",(x+dx,y-.28,h),(.083,.083,.096),0xDC8444)
        box("Swing seat",(x+1.625,y-.28,.74),(1.25,.53,.16),0xE78C41,.075)
        box("Painted seat edge",(x+1.625,y-.548,.74),(1.10,.018,.041),0xFFE5AF,.007)
    if main and night:
        lamp("Firefly haze",(x,y-1.05,1.15),0xFFC468,14,.7)


def fence():
    # Rounded tops, gently uneven heights, a double rail and flush wooden pegs.
    for z in [.25,.66]:
        box("Honey rail",(0,7.99,z),(34,.175,.166),0xD99669,.039)
    for i in range(-23,24):
        x, y, h = .71*i, 7.84, .93+.043*sin(i*2.25)
        path = [(-.22,-.05),(.22,-.05),(.22,h-.20),(0,h),(-.22,h-.20)]
        v = [(x+dx,y+q,z) for q in [-.088,.088] for dx,z in path]
        f = [(0,1,2,3,4),(9,8,7,6,5)]+[(j,j+5,(j+1)%5+5,(j+1)%5) for j in range(5)]
        face("Vanilla picket",v,f,0xFFEAC1,.038)
        if abs(x) < 9:
            ball("Wooden peg",(x,y-.085,.66),(.044,.022,.044),0xBE8662)


def build(night):
    rng = random.Random(71)
    # A subtle lighter patch keeps the paws readable in a broad, level clearing.
    # Cooler meadow tones in moonlight bring out the fireflies.
    box("Grass",(0,1,-.44),(37,24,.85),0x78AC81 if night else 0x90BE61,.3)
    ball("Meadow clearing",(0,-3,-.148),(12.28,9.45,.215),0x89BE8D if night else 0xA0CA6C)
    for i in range(-3,4):
        x=5.25*i
        ball("Rolling hills",(x,12.6,-.61),(4.1,2.1,1.81+.55*sin(i*2.32)),
             (0x76BFA7,0x6DC0AD,0x86CBA6)[i%3])
        ball("Lower foothills",(x-1.6,10.7,-.65),(4.16,2.1,1.38+.36*cos(i*1.88)),
             (0x6AAF81,0x89C679,0x68AD82)[i%3])
    for i in range(-18,19):
        r = rng.uniform(.51,.89)
        ball("Hedgerow",(i*.927,8.89+rng.uniform(-.16,.22),rng.uniform(.12,.46)),
             (r*1.1,r,r),rng.choice([0x559B61,0x478B59,0x73A457]))
    if not night:
        for x,y,z,k in [(-1.49,14.9,1.31,.55),(8.35,14.6,1.78,.96),(-10.2,14.5,.97,1.14),(12.8,15.2,1.08,.55)]:
            for u,h,r in [(-.77,0,.55),(-.18,.21,.68),(.49,.06,.56),(1,0,.33)]:
                ball("Cloudbank",(x+u*k,y,z+h*k),(r*k,.47*k,.74*r*k),0xFFF7E7)
    fence()
    for x,y,k,pink in [(-15.1,5.2,1.1,True),(-11.6,6.28,.86,False),
                       (-8.66,6.6,.69,False),(9.69,6.75,.77,True),
                       (13.5,5.61,1.08,False)]:
        canopy(x,y,k,pink,False,night)
    canopy(-5.27,5.47,1.06,True,True,night)
    canopy(4.88,5.86,.96,False,True,night)

    # A harvest crate with two slatted sides and a bright row of apples.
    x,y = 6.34,4.74
    for side in [-1,1]:
        box("Crate end",(x+.745*side,y,.34),(.106,.83,.68),0xBF633F,.035)
        for h in [.16,.475]:
            box("Crate slat",(x,y+.39*side,h),(1.5,.075,.26),0xE99456,.032)
    for i in range(6):
        apple(x+(i%3-1)*.43,y+.17*(-1 if i<3 else 1),.58+(i%2)*.097,.224,
              0xD33241 if i%3 else 0xFCAC31, 1 if i%2 else -1)

    # Three levels of foliage keep narrow, regular and wide scenes composed.
    for side in [-1,1]:
        for i in range(9):
            x = side*(4.6+i*1.52)
            y = .8*sin(i*1.35)+4.31
            ball("Grassy bank",(x,y,-.22),(1.43,1.18,rng.uniform(.35,.64)),0x69A477 if night else 0x77B057)
        for a,b in [(3.97,-4.8),(5.94,-1.95),(7.33,-4.12),(3.90,3.02),
                    (9.67,.11),(10.13,-5.3),(12.65,2.7),(14.52,-3.24),(15.42,1.18)]:
            x, y = side*a, b+rng.uniform(-.86,.86)
            for i in range(3):
                u = x+(.38*(i-1)+rng.uniform(-.06,.07))*side
                t = y+rng.uniform(-.48,.48)
                h = rng.uniform(.33,.51) + .09*(i==1)
                r = rng.uniform(.108,.175)
                rope("Wildflower stem",[(u,t,-.045),(u,t,h)],.021,0x52904D)
                ball("Leaf",(u+side*.09,t-.09,h*.44),(.19,.082,.047),0x4D9152,(.24,-.6*side,-.42*side))
                flower(u,t,h,r,(0xFFF4D6,0xFFB63A,0xFF797A)[i],0xF38029 if i==1 else 0xFFC142,
                       rng.uniform(.49,.99),rng.uniform(-.5,.5))
    for i in range(12):
        x = rng.choice([-1,1])*rng.uniform(3.05,15.1)
        y = rng.uniform(-4.35,3.69)
        for j in [-1,1]:
            ball("Grass tuft",(x+j*.065,y,.08),(.055,.039,.135),0x709A68 if night else 0x80AA4D,(0,.5*j,.14))
    if night:
        for i in range(34):
            x = rng.choice([-1,1])*rng.uniform(2.68,15.58)
            y = rng.uniform(-1.3,6.6)
            r = rng.uniform(.031,.063)
            ball("Glow bug",(x,y,rng.uniform(.35,2.6)),(r,r,r),glow(0xFFDF82,3.6))
