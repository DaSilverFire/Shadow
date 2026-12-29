"""An alpine village on the edge of a snowy play field."""
from kit import *

def chalet(x, y, k, night):
    wood = 0x985345
    bark = 0x703E34
    warm = glow(0xFFA032,3.4) if night else 0xFFD68C
    cream = 0xFFE5B0
    snow = 0xFFF8ED
    def part(label,u,v,h,w,l,d,tint,b=.035,t=0):
        return box(label,(x+k*u,y+k*v,h*k),(w*k,l*k,d*k),tint,b*k,(0,t,0))
    part('Cedar cabin',0,0,.78,2.48,1.88,1.61,wood,.08)
    # A real gable with slightly overhanging shingles.
    face('Timber gables', [(x+u*k,y+v*k,h*k) for v in (-.945,.945) for u,h in [(-1.24,1.54),(1.24,1.54),(0,2.76)]],
        [(0,1,2),(5,4,3),(0,3,4,1),(1,4,5,2),(2,5,3,0)],0xCE7740)
    for i in range(8):
        part('Weatherboard',0,-.941,.14+.182*i,2.52,.085,.169,0xDA7748 if i%2 else 0xD36A40,.023)
    for s in (-1,1):
        part('Corner joinery',s*1.18,-.96,.78,.149,.222,1.54,bark)
        part('Cinnamon shingles',s*.70,0,2.095,2.187,2.63,.225,0xBA4735,.061,s*.77)
        part('Icing on the roof',s*.735,.0,2.239,2.217,2.66,.21,snow,.09,s*.77)
        for j in range(6):
            u=(.175+.225*j)
            ball('Roof drift',(x+s*u*k,y-1.245*k,(2.935-u*.96)*k),(.174*k,.13*k,(.11+.04*cos(j))*k),snow)
        part('Jamb',s*.776,-1,.844,.6,.105,.674,bark)
        part('Light behind glass',s*.776,-1.063,.844,.476,.03,.521,warm)
        part('Muntin',s*.776,-1.096,.844,.055,.052,.61,cream)
        part('Transom',s*.776,-1.096,.844,.527,.04,.05,cream)
        part('Window sill',s*.776,-1.105,.511,.665,.28,.095,snow)
    part('Door frame',0,-1,.61,.758,.096,1.32,cream)
    part('Pine door',0,-1.072,.58,.611,.101,1.23,0x376766)
    ball('Brass bell',(x+.211*k,y-1.142*k,.58*k),(.055*k,)*3,0xFFB127)
    part('Step',0,-1.316,.071,.899,.64,.142,0x945334)
    part('Snow on the step',0,-1.39,.143,.91,.56,.056,snow)
    part('Porch roof',0,-1.192,1.34,1.008,.678,.136,bark)
    part('Snow on porch',0,-1.192,1.42,1.057,.69,.102,snow)
    cone('Round attic window',(x,y-.96*k,1.973*k),.302*k,.302*k,.127*k,bark,.03*k,(pi/2,0,0))
    cone('Glow in the loft',(x,y-1.044*k,1.973*k),.217*k,.217*k,.066*k,warm,.012*k,(pi/2,0,0))
    part('Loft bar',0,-1.101,1.973,.053,.057,.485,cream)
    part('Loft bar',0,-1.101,1.973,.485,.057,.053,cream)
    part('Brick chimney',.77,.38,2.582,.386,.468,.91,0x954339)
    part('Chimney crown',.77,.38,3.026,.513,.64,.161,bark)
    part('Snow cap',.77,.38,3.144,.517,.633,.11,snow)
    for i in range(4):
        ball('Little puff',(x+(.77+.116*i)*k,y+.39*k,(3.376+.212*i)*k),((.096+.035*i)*k,)*3,0xD2DFEF)
    if night:
        lamp('Lantern in the snow',(x,y-1.78*k,.87*k),0xFF9529,36*k*k,.48*k)

def fir(x,y,k,night):
    cone('Pine trunk',(x,y,.42*k),.17*k,.097*k,.88*k,0x884D3F)
    for j,(h,r) in enumerate([(.94,.846),(1.57,.648),(2.094,.434)]):
        depth=1.445-.257*j
        cone('Spruce boughs',(x,y,h*k),r*k,.045*k,depth*k,0x276862 if j==0 else 0x45847B,.074*k,sides=11)
        cone('Snowy tips',(x,y,(h+.152)*k),r*.916*k,.03*k,(depth-.116)*k,0xF4F9FC,.082*k,sides=11)
    ball('Snow drift',(x,y,.035*k),(.51*k,.49*k,.18*k),0xF2F5FD)

def peak(x,y,h,w,c):
    # Faceted faces, irregular snow line, slightly rounded ridge.
    n=9
    def ring(t,edge=False,extra=0):
        points=[]
        for j in range(n):
            a=2*pi*j/n
            f=t+(.07*sin(j*3.17+x*.48)+.064*cos(2.613*j) if edge else 0)
            r=(1-f+extra)*(1+.14*sin(3*a+x))
            points.append((x+w*r*cos(a)+.15*f*w,y+r*sin(a),h*f-.12))
        return points
    def mountain(name,lo,hi,mat):
        fs=[(j,(j+1)%n,(j+1)%n+n,j+n) for j in range(n)]
        fs.extend([tuple(reversed(range(n))),tuple(range(n,n*2))])
        face(name,lo+hi,fs,mat,.036)
    mountain('The ridge',ring(0),ring(.991),c)
    mountain('Snow line',ring(.635,True,.035),ring(1.017,False,.04),0xE6F3FF)

def build(night):
    rng=random.Random(3059)
    box('Snowfield',(0,1.5,-.16),(48,24,.314),0xD4E8FE if not night else 0xB7D3FB,.04)
    for j,x in enumerate([-16,-12.4,-9.2,-5.7,-3.1,.92,4,7.9,11.6,15.7]):
        peak(x,12.8+(.84 if j%2 else 0),[2.9,2.18,3.17,2.36,2.19,2.66,2.11,2.8,2.3,3.12][j],3.47,
             [0x6D80AB,0x7F9BB7,0x6784A3][j%3])
    for j in range(12):
        x=(j-5.5)*3.21
        ball("Gentle rise",(x,10.15,-.037),(3.66,2.13,rng.uniform(.64,1.26)),0xDAEDFF)
    for j in range(29):
        x=(j-14)*1.172
        if 1.59<x<4.95 or -5.47<x< -2.5: continue
        fir(x,8.4+rng.uniform(-.6,.66),rng.uniform(.35,.721),night)
    chalet(3.37,6.39,.911,night)
    chalet(-9.23,6.68,.688,night)
    for x,y,k in [(-14.19,6.2,1.31),(-12.74,4.32,.72),(-6.37,6.4,.92),(-4.61,6.1,1.21),
                  (-3.46,5.89,.81),(-2.76,6.22,.48),(5.32,5.48,1.127),(6.46,6.44,.682),
                  (8.5,5.72,1.15),(10.11,5.39,.824),(12.91,4.75,1.35),(14.4,6.42,.971)]:
        fir(x,y,k,night)
    for x in (-13,-6.48,6.99,12.5):
        for s in (-1,0,1):
            box("Fence post",(x+s*1.38,3.82,.398),(.167,.224,.796),0x9A6250,.04)
            ball("Fresh snow",(x+s*1.38,3.82,.816),(.124,.138,.079),0xF5FBFF)
        for h in (.226,.563):
            box('Rail',(x,3.75,h),(2.91,.18,.131),0xB47E60,.027)
            box('Snow line',(x,3.74,h+.08),(2.89,.204,.062),0xF1F6FC,.03)
    for s in (-1,1):
        for i in range(16):
            x=s*rng.uniform(4.16,16.65)
            y=rng.uniform(-6,4.11)
            ball("Shallow drift",(x,y,0),(rng.uniform(.36,1.33),.419,.115),0xCADFF4 if night else 0xEDF6FF)
    if night:
        for j in range(44):
            ball('Falling flake',(rng.uniform(-14,14),rng.uniform(5.7,10.21),rng.uniform(.44,3.41)),(rng.uniform(.021,.043),)*3,glow(0xEDF8FF,1.55))
