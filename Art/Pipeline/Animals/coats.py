"""Fur, silhouettes, eyes and menu palette for the family rigs."""
from dataclasses import dataclass
import numpy as np
from surface import smooth, rabbit_ear
from pigments import blend, rgb, spot
import forest
import riverside
import grove
import hearth
import wildcats
import pond
import playroom
import pocket

BASES={
    "Koda": (.092,.554,1.,.826,.255),
    "Sunny": (.077,.595,1.,.839,.255),
    "Pepper": (.018,.564,1.,.81,.255),
    "Bruno": (.137,.537,1.046,.772,.317),
    "Pebble": (.132,.568,1.,0.,0.),
    "Frankie": (.032,.518,.95,.929,.247),
}

@dataclass(frozen=True)
class Design:
    base:str
    species:str
    breed:str
    pigments:str  # main, undercoat, points, eye, page, outline
    head:tuple
    trunk:tuple # body width, ruff, haunch, tuft size
    tail:tuple # articulated length, radii, feathering
    ears:object=None
    nose:float=1.
    silhouette:str=""

    @property
    def palette(self):
        return [rgb(k) for k in self.pigments.split()]

    def params(self):
        return dict(shape=self.head,ear=None if self.species=="rabbit" else self.ears,
                    rabbit=self.ears if self.species=="rabbit" else None,
                    tufts=self.trunk[-1],poodle=self.base=="Sunny",pug=self.base=="Bruno",
                    silhouette=self.silhouette)


BOOK={
    "Yuzu": Design("Koda","dog","Shiba Inu","DD7133 FFF0D3 A53D23 784323 FFC777 7F4230",
        (.13,.558,.969,.805,.257),(.96,.04,.085,0),
        (9.1,(.103,.138,.164,.186,.188,.158,.123),.012),(.446,.805,.277,.069,.036,.025,.036),.965),
    "Fifi": Design("Sunny","dog","Poodle","D28952 FFDBA2 7D3F2C 89432D FFBCAB 743933",
        (.069,.535,.951,.865,.221),(.868,.104,.024,0),
        (8.24,(.114,.09,.053,.043,.043,.047,.091,.222,.197),.095),None,.869),
    "Bean": Design("Bruno","dog","Pug","EAC495 FCF0CA 423035 99643A F9D284 765047",
        (.162,.564,1.09,.718,.325),(.971,.017,.072,0),
        (6.37,(.097,.082,.089,.097,.081,.064),0),None,.963),
    "Ranger": Design("Koda","dog","German shepherd","BD7437 F5BE76 392E39 945322 E4D294 694739",
        (.084,.60,1.,.898,.26),(1.003,.023,.023,.158),
        (10.75,(.133,.147,.168,.166,.178,.139,.083),.044),(.441,1.036,.282,.052,.057,.004,.035),1.067),
    "Dash": Design("Pepper","dog","Dalmatian","F8F6EF FFFFFF 282937 73A5CE A9D9F7 5B6580",
        (.016,.553,.962,.86,.226),(.964,.018,.052,0),
        (10.46,(.112,.101,.081,.071,.057,.042),0),None,.986),
    "Ember": Design("Koda","fox","Red fox","E56327 FFF0CD 3E2531 F0AB31 FFBC78 993F24",
        (.049,.547,.97,.904,.225),(.872,.19,.068,.202),
        (10.61,(.114,.145,.183,.211,.235,.23,.197,.128,.049),.051),(.522,.951,.317,.041,.054,.008,-.025),.862),
    "Cinder": Design("Koda","fox","Silver fox","656982 EDE9EB 232238 80DCCB BEC2FC 41405F",
        (.066,.552,.984,.935,.217),(.89,.194,.068,.212),
        (10.82,(.111,.16,.198,.222,.24,.226,.19,.11,.044),.054),(.519,.931,.322,.044,.035,-.01,.032),.893),
    "Frost": Design("Koda","fox","Arctic fox","EAF2FF FFFFFF 9DABCA 54A4EB AFE9FF 7E93B8",
        (.118,.604,.999,.863,.244),(.945,.221,.123,.189),
        (9.9,(.136,.19,.215,.25,.253,.229,.195,.123,.074),.045),(.414,.795,.277,.103,.012,.014,.018),.894),
    "Dune": Design("Koda","fox","Fennec fox","EEB96D FFF7DF 814A3C 93A349 FFDF94 AD7746",
        (.058,.532,.901,.839,.21),(.771,.128,.014,.167),
        (9.61,(.095,.11,.142,.167,.184,.164,.131,.086,.049),.036),(.786,1.184,.379,.066,.097,.064,.066),.754),
    "Clover": Design("Pebble","rabbit","Cinnamon rabbit","D7864F FFF3DD 82412F AE5C36 BBE79B 924D42",
        (.126,.57,.962,0,0),(.899,.019,.159,0),
        (1.92,(.104,.167,.196,.195,.182),.062),(.486,.338,1.282)),
    "Button": Design("Pebble","rabbit","Dutch rabbit","434155 FFFCF0 26233A 936037 B1E5D7 41435B",
        (.122,.562,.948,0,0),(.893,.017,.14,0),
        (1.86,(.105,.16,.189,.192,.179),.043),(.349,.461,1.242)),
    "Cloud": Design("Pebble","rabbit","Snow rabbit","FAFDFF FFFFFF C2CCE5 7297E1 E5CDFD 93A4C6",
        (.144,.584,.986,0,0),(.935,.054,.19,0),
        (1.947,(.108,.174,.209,.213,.186),.056),(.42,.423,1.295)),
    "Maple": Design("Pebble","rabbit","Lop rabbit","D49363 FFF1D6 A05C40 A35B43 FEC597 875444",
        (.131,.572,.939,0,0),(.907,.037,.16,0),
        (1.76,(.114,.17,.193,.192,.17),.048),"lop"),
    "Sage": Design("Koda","fox","Gray fox","888986 FFF5DC 292832 826329 E9CF8C 483D3A",
        (.083,.536,.937,.884,.213),(.828,.155,.068,.164),
        (10.32,(.114,.151,.177,.196,.214,.209,.177,.115,.057),.041),(.513,.878,.29,.067,.055,.02,.017),.817),
    "Rowan": Design("Koda","fox","Cross fox","CC6731 FBEAD0 27202A B96E2D FFBB89 6B3929",
        (.074,.565,.992,.919,.219),(.899,.216,.094,.227),
        (10.91,(.112,.169,.202,.218,.246,.24,.211,.154,.067),.052),(.554,.933,.311,.054,.045,.013,-.011),.875),
    "Radar": Design("Koda","fox","Bat-eared fox","C5A277 F4E7C9 37303A 93623D F4D99E 604F47",
        (.047,.525,.907,.85,.21),(.786,.134,.027,.129),
        (9.44,(.096,.135,.173,.178,.161,.14,.108,.057),.033),(.758,1.09,.311,.125,.091,.059,.105),.765),
    "Birch": Design("Koda","fox","Marble fox","F7F1E6 FFFFFD 332E3C 7D967F B0DED1 756E88",
        (.103,.579,.994,.892,.234),(.926,.219,.122,.195),
        (10.71,(.119,.159,.212,.247,.251,.232,.192,.132,.061),.053),(.505,.91,.299,.054,.057,-.006,.034),.861),
    "Pip": Design("Pebble","rabbit","Netherland dwarf","40323A FFDEA6 231E2B 9B6942 FFD695 554049",
        (.156,.598,.947,0,0),(.849,.038,.156,0),
        (1.74,(.083,.143,.172,.159,.118),.036),(.322,.277,.902),silhouette="dwarf"),
    "Truffle": Design("Pebble","rabbit","Harlequin","E99746 F8D09A 332732 956132 FFCD90 7F4E38",
        (.107,.554,.927,0,0),(.874,.018,.16,0),
        (1.82,(.099,.141,.16,.154,.131),.04),(.533,.39,1.222)),
    "Freckles": Design("Pebble","rabbit","English Spot","FFFAEB FFFEF8 433946 795043 B5D9E9 716B7F",
        (.089,.555,.918,0,0),(.829,.016,.121,0),
        (1.83,(.088,.157,.169,.167,.135),.027),(.398,.553,1.309)),
    "Thistle": Design("Pebble","rabbit","Lionhead","BC7A48 FFEAC0 774732 674932 FFDC95 986543",
        (.155,.576,.956,0,0),(.913,.161,.146,0),
        (1.88,(.101,.183,.188,.182,.15),.059),(.434,.361,1.157),silhouette="mane"),
    "Jun": Design("Koda","redPanda","Himalayan red panda","CA5026 FFF1D4 281E29 774126 FFBA81 733524",
        (.122,.593,1.018,.776,.246),(1.045,.112,.038,.175),
        (10.70,(.127,.196,.228,.246,.251,.243,.225,.176,.125),.041),
        (.536,.54,.215,.28,.43,.025,.022),.794,"panda"),
    "Saffron": Design("Koda","redPanda","Chinese red panda","A9311C FDEBC9 211C23 854329 FEAF85 6D3021",
        (.137,.586,1.048,.785,.252),(1.087,.123,.063,.21),
        (10.96,(.139,.184,.226,.234,.25,.26,.224,.185,.128),.052),
        (.568,.544,.216,.263,.49,.005,.013),.857,"panda"),
    "Cedar": Design("Koda","redPanda","Golden red panda","E78639 FFF5D4 482C2D 976133 FFD380 8B4E24",
        (.133,.611,.973,.765,.246),(.945,.098,.075,.16),
        (10.20,(.119,.184,.222,.24,.255,.227,.209,.186,.107),.044),
        (.504,.573,.202,.262,.344,.012,.021),.759,"panda"),
    "Bandit": Design("Koda","raccoon","Gray raccoon","888481 F5EADB 25232C 805039 AAD5DC 47404B",
        (.142,.548,.979,.847,.213),(.944,.085,.148,.158),
        (9.39,(.141,.171,.19,.201,.207,.203,.179,.121,.08),.035),
        (.498,.528,.193,.216,.327,.011,.018),.89,"raccoon"),
    "Nutmeg": Design("Koda","raccoon","Cinnamon raccoon","BD865D FFF0D4 56372D 976031 F0CB94 715041",
        (.13,.564,.947,.827,.214),(.895,.088,.148,.123),
        (9.69,(.133,.156,.195,.198,.208,.204,.173,.141,.091),.041),
        (.488,.544,.202,.229,.427,.013,.028),.829,"raccoon"),
    "Ash": Design("Koda","raccoon","Charcoal raccoon","595866 D7D6D3 1B1926 7B634D B7C9F3 403B58",
        (.154,.566,1.016,.857,.223),(1.016,.076,.158,.186),
        (9.71,(.132,.165,.185,.189,.198,.19,.176,.139,.106),.046),
        (.517,.514,.201,.205,.29,.026,.033),.922,"raccoon"),
}


BOOK.update(riverside.designs(Design))
GROVE = grove.designs(Design, BOOK)
BOOK.update(GROVE)
HEARTH = hearth.designs(BOOK)
BOOK.update(HEARTH)
WILDCATS = wildcats.designs(Design)
BOOK.update(WILDCATS)
SMALL = pocket.designs(BOOK)
BOOK.update(SMALL)
POND = pond.designs(Design)
BOOK.update(POND)
PLAYROOM = playroom.designs(Design)
BOOK.update(PLAYROOM)

def dapple(points,amount,seed,limit):
    rng=np.random.default_rng(seed)
    samples=points[limit]
    selected=[]
    for k in rng.permutation(len(samples)):
        at=samples[k]
        r=rng.uniform(.044,.103)
        if all(np.linalg.norm(at-centre)>r+rad+.067 for centre,rad,_ in selected):
            selected.append((at,r,rng.uniform(.8,1.21,3)))
            if len(selected)>=amount:break
    mark=np.zeros(len(points))
    for at,r,proportions in selected:
        mark=np.maximum(mark,spot(*points.T,at,r*proportions))
    return mark


def body(points,name):
    design=BOOK[name]
    if name in POND:
        return pond.body(points,design)
    if name in PLAYROOM:
        return playroom.body(points,design)
    width,ruff,haunch,_=design.trunk
    x,y,z=points.T.copy()
    protect=smooth(.281,.896,z)
    collar=smooth(.224,.59,-y)*smooth(1.59,1.09,z)
    rear=smooth(.09,.67,y)
    points[:,0]*=1+protect*(width-1+ruff*collar+haunch*rear)
    points[:,1]-=.37*ruff*protect*collar
    points[:,2]+=.57*haunch*protect*rear
    x,y,z=points.T
    a=np.abs(x)
    base,milk,tip,*_=design.palette
    contour=.801+.068*np.cos(4*y)-.06*a
    chest=np.minimum(.356-.19*(1-z)-a,-y-.34+.072*np.cos(12*x))
    bib=smooth(-.024,.026,chest)
    belly=smooth(contour-.032,contour+.047,z)
    socks=smooth(.347,.27,z)
    if name in SMALL:
        if name in riverside.names:
            shade=riverside.coat(points,name,design)
        elif name in HEARTH:
            shade=hearth.body(points,name,design)
        else:
            shade=grove.coat(points,name,design)
        return pocket.body(points,shade,design)
    if name in riverside.names:
        return riverside.coat(points,name,design)
    if name in WILDCATS:
        return wildcats.body(points,name,design)
    if name in HEARTH:
        return hearth.body(points,name,design)
    if name in GROVE:
        return grove.coat(points,name,design)
    if name in forest.names:
        return forest.coat(points,name,design)
    coat=blend(base,milk,.74*(1.-belly))
    if design.species=="fox":
        coat=blend(base,tip,smooth(.917,1.269,z)*(.24 if name!="Frost" else .13))
        breast=smooth(-.044,.035,np.minimum(-y-.338,.427-.46*abs(.884-z)-a+.031*np.sin(23*z+5*a)))
        coat=blend(coat,milk,np.maximum(breast,.91*smooth(.726,.48,z)))
        coat=blend(coat,tip,smooth(.603,.5,z+.054*np.cos(y*6))*(.32 if name in ("Dune","Frost") else 1))
        if name in ("Dune","Frost"):coat=blend(coat,milk,socks)
    elif design.species=="rabbit":
        if name=="Button":
            coat=blend(base,milk,smooth(.091,.048,y-.06*np.cos(x*7)-.05*(z-.6)))
        elif name=="Cloud":
            coat=blend(milk,tip,.294*smooth(.881,.27,z))
        else:coat=blend(base,milk,np.maximum(.81*(1.-belly),bib))
        coat=blend(coat,milk,socks)
    elif name=="Dash":
        coat=blend(base,tip,dapple(points,54,9273,(z>.231)&(z<1.435)))
    elif name=="Ranger":
        saddle=smooth(.70,.748,z-.20*smooth(.09,.52,-y)-.09*np.cos(5*y+1.3))
        coat=blend(base,milk,np.maximum(bib,smooth(.574,.242,z))*.87)
        coat=blend(coat,tip,saddle)
    elif name=="Bean":
        coat=blend(base,tip,.33*smooth(.81,1.28,z)*np.exp(-10*x*x))
        coat=blend(coat,milk,np.maximum(bib,socks)*.65)
    elif name=="Fifi":
        curls=.033*np.cos(32*y+24*z)*np.sin(27*x-22*z)
        coat=blend(base,milk,.41-.27*belly+curls)
        coat=blend(coat,tip,.29*smooth(.37,.17,z))
        # Soft clipped cuffs sit above the original paws.
        points[:,0]+=.074*np.exp(-((z-.391)/.086)**2)*np.tanh((a-.282)*8)*np.sign(x)*smooth(.17,.36,z)
        points[:,1]+=.062*np.exp(-((z-.391)/.09)**2)*np.tanh((np.abs(y)-.48)*7)*np.sign(y)*smooth(.19,.39,z)
    else:
        coat=blend(base,tip,.19*smooth(.867,1.19,z))
        coat=blend(coat,milk,np.maximum.reduce([bib,socks,smooth(.702,.598,z)]))
    return coat


def head(local,name):
    design=BOOK[name]
    if name in POND:
        return pond.face(local,design)
    if name in PLAYROOM:
        return playroom.face(local,design)
    if name in SMALL:
        if name in riverside.names:
            shade=riverside.face(local,name,design)
        elif name in HEARTH:
            shade=hearth.face(local,name,design)
        else:
            shade=grove.face(local,name,design)
        return pocket.face(local,shade,name,design)
    if name in riverside.names:
        return riverside.face(local,name,design)
    if name in WILDCATS:
        return wildcats.face(local,name,design)
    if name in HEARTH:
        return hearth.face(local,name,design)
    if name in GROVE:
        return grove.face(local,name,design)
    if name in forest.names:
        return forest.face(local,name,design)
    base,milk,tip,*_=design.palette
    x,y,z=local.T
    a=np.abs(x)
    front=smooth(.147,.497,-y)
    top=smooth(.177,.53,z)
    cheeks=smooth(.011,-.052,z+.157-.172*a)
    brow=spot(a,y,z,(.281,-.55,.193),(.119,.194,.05))
    chin=smooth(.08,-.022,z+.109-.28*a**2)*front
    color=blend(base,tip,.106*top)
    if design.species=="fox":
        fade=.28*a+.047*np.sin(a*11)
        cream=smooth(-.041,.018,fade-.191-z-.56*smooth(.16,.40,y))
        snip=smooth(.084,.024,a-.674*np.maximum(-z-.064,0))*front*smooth(.308,-.053,z)
        color=blend(base,milk,np.maximum(cream,snip))
        arch=z+.045-.345*(a-.411)
        color=blend(color,tip,.17*smooth(.189,.57,z)*smooth(.067,.27,a))
        trail=smooth(.067,.011,np.abs(arch))*smooth(.33,.416,a)*smooth(.661,.57,a)*smooth(.13,.416,-y)
        color=blend(color,tip,.62*trail if name!="Frost" else .18*trail)
        color=blend(color,milk,(.54 if name!="Cinder" else .78)*brow)
    elif design.species=="rabbit":
        chin=smooth(.033,-.014,z+.103+.59*a*a)*front
        if name=="Button":
            chin=np.maximum(chin,smooth(.026,-.012,a-.045-.143*smooth(.243,-.182,z))*front)
        elif name=="Maple":
            chin=np.maximum(chin,smooth(.024,-.014,a-.077-.14*smooth(.282,-.092,z))*front)
        elif name=="Clover":
            chin=np.maximum(chin,.89*smooth(.018,-.029,a-.047+.11*(z+.066))*front)
        color=blend(color,milk,chin)
        cheek=spot(a,y,z,(.343,-.538,-.239),(.106,.118,.047))
        color=blend(color,rgb("E78A91"),.29*cheek)
        if name=="Maple":
            edge=smooth(.586,.696,a)*smooth(-.552,-.307,y)
            color=blend(color,tip,edge)
            inner=spot(a,y,z,(.825,-.37,-.174),(.129,.178,.325))
            color=blend(color,rgb("F0A19D"),.98*inner)
            color=blend(color,milk,.96*edge*smooth(-.358,-.49,z))
        else:
            left,right,height=design.ears
            length=np.where(x>0,height,height-.045)
            _,inside=rabbit_ear(a,y,z,np.where(x>0,left,right),np.where(x>0,.054,.028),length)
            color=blend(color,tip,.24*smooth(.77,1.246,z))
            color=blend(color,blend(rgb("DB7784"),rgb("FFC0B3"),smooth(.581,1.18,z)),inside)
    elif name=="Yuzu":
        color=blend(color,milk,np.maximum(brow,smooth(.014,-.038,z+.171-.175*a+.059*np.sin(a*8.9))*smooth(.23,.043,y)))
        color=blend(color,milk,front*smooth(.218,.128,np.hypot(a*.55,z+.209)))
    elif name=="Ranger":
        mask=smooth(.452,.318,np.hypot(a*.91,z+.168))*front
        band=smooth(.026,-.036,z+.155-.174*a)*.43*front
        color=blend(color,milk,band)
        cap=np.maximum(smooth(.04,-.044,a-.063-.618*np.maximum(z-.062,0))*front,
                       smooth(-.09,.093,z+.29*y-.12+.052*np.cos(8*x))*(1-front))
        color=blend(color,tip,np.maximum(mask,cap*.99))
        color=blend(color,base,.21*smooth(.52,.86,-y)*smooth(.083,-.126,z))
        color=blend(color,milk,brow)
    elif name=="Bean":
        mask=np.maximum(smooth(.449,.365,np.hypot(x,(z+.252)*1.1)),
                        smooth(.277,.163,np.hypot(a-.324,z-.013)))
        color=blend(color,tip,mask*smooth(.246,.442,-y))
        for k in range(2):
            wrinkle=np.exp(-((z-.166-k*.087+.163*a-.045*np.cos(13*x))/.026)**2)
            color=blend(color,tip,.41*wrinkle*front*smooth(.49,.233,a))
    elif name=="Dash":
        sample=(y>-.397)|(z>.242)
        dots=dapple(local,25,1224,sample)
        dots=np.maximum(dots,spot(x,y,z,(.493,-.38,.03),(.108,.142,.128)))
        color=blend(color,tip,dots)
    else:
        curls=.044*np.cos(29*x+8*z)*np.cos(27*y+25*z)
        color=blend(base,milk,.07+(.44+curls)*smooth(.26,.466,z))
        color=blend(color,milk,.77*chin)
    if design.ears and design.species!="rabbit":
        end,high,width,point,flare,lean,bend=design.ears
        t=np.clip((z-.235)/(high-.235),0,1)
        cx=.31+(end-.31)*t+lean*np.sin(t*np.pi)
        r=width+(point-width)*t+4*flare*t*(1-t)
        dx=a-cx
        v=y-.02+.32*dx+bend*t
        s=dx-.31*v
        inside=smooth(.81,.57,np.abs(s)/r)*smooth(.332,.514,t)*smooth(.95,.806,t)*smooth(.038,-.043,v)\
             *smooth(-.298,-.141,v)*smooth(.236,.338,a)*smooth(.375,.516,z)
        rim=smooth(.38+.13*np.cos(9*dx),.55+.13*np.cos(9*dx),t)
        if name=="Yuzu":rim*=.15
        if name=="Frost":rim*=.42
        color=blend(color,tip,rim)
        inner=rgb("FFBAA2") if name=="Dune" else rgb("DE9897")
        if name=="Cinder":inner=rgb("AA6F88")
        if name=="Ranger":inner=rgb("996052")
        color=blend(color,inner,inside)
    return color


def tail(t,name):
    design=BOOK[name]
    if name in POND:
        return pond.tail(t,design)
    if name in PLAYROOM:
        return playroom.tail(t,design)
    if design.species=="squirrel":
        return pocket.plume(t,grove.tail(t,name,design),design)
    if name in riverside.names:
        return riverside.tail(t,name,design)
    if name in WILDCATS:
        return wildcats.tail(t,name,design)
    if name in HEARTH:
        return hearth.tail(t,name,design)
    if name in GROVE:
        return grove.tail(t,name,design)
    if name in forest.names:
        return forest.brush(t,name,design)
    base,milk,tip,*_=design.palette
    if design.species=="rabbit":
        return blend(base,milk,smooth(.01,.46,t))
    if name=="Fifi":return blend(base,milk,smooth(.617,.694,t)*.56)
    if name=="Dash": return blend(base,tip,np.maximum(smooth(.881,.928,t),.888*smooth(.57,.93,np.sin(t*19))))
    if name=="Ranger":return blend(base,tip,smooth(.276,.861,t))
    if name=="Bean":return blend(base,tip,smooth(.57,.91,t)*.73)
    if name=="Yuzu":return blend(base,milk,smooth(.59,.76,t))
    if name=="Dune":return blend(base,tip,smooth(.738,.804,t))
    if name=="Frost":return blend(milk,tip,.41*smooth(.689,.951,t))
    return blend(blend(tip,base,smooth(.064,.37,t)),milk,smooth(.687,.726,t))
