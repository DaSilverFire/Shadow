"""Distinct animal markings in local mesh coordinates.

Broad colour islands are the first pass. Small flecks are deterministic
and low contrast so a moving coat has no animated grain.
"""
import numpy as np
from pigments import blend, rgb, spot
from surface import bowl, rabbit_ear, smooth

names = {"Jun","Saffron","Cedar","Bandit","Nutmeg","Ash","Sage","Rowan",
         "Radar","Birch","Thistle","Pip","Freckles","Truffle"}


def ticking(x,y,z):
    return .5+.23*np.sin(40*y-11*z)*np.sin(62*x+37*z)+.24*np.cos(41*x+24*y-22*z)


def coat(points,name,d):
    x,y,z=points.T
    a=np.abs(x)
    main,ivory,dark,*_=d.palette
    if d.species=="redPanda":
        # A dark apron between the forelegs and a continuous russet cape.
        hem=.758+.092*np.cos(4*y)-.16*smooth(.3,.82,y)+.27*smooth(.205,.653,-y)
        hem+=.033*np.sin(23*y+9*x)
        cape=blend(main,rgb("FFB950"),.18*smooth(.85,1.371,z)+.036*ticking(x,y,z))
        leg=blend(dark,rgb("6A3028"),.19*smooth(.31,.86,z))
        return blend(leg,cape,smooth(-.045,.054,z-hem))
    if d.species=="raccoon":
        mantle=blend(main,dark,smooth(.914,1.46,z)*(.31+.18*np.cos(4*x))+.14*ticking(x,y,z))
        mantle=blend(mantle,ivory,.42*smooth(.84,.496,z))
        bib=smooth(.02,-.036,a+.27*abs(z-.94)-.346)*smooth(.39,.639,-y)
        mantle=blend(mantle,ivory,.91*bib)
        fingers=np.maximum(0,np.cos((a-.304)*86))
        hands=blend(dark,main,.4*fingers*smooth(.55,.686,abs(y))*smooth(.229,.126,z))
        return blend(mantle,hands,smooth(.518,.349,z+.036*np.sin(y*12)))
    if d.species=="fox":
        return fox_back(x,y,z,name,d)
    return bunny_back(x,y,z,name,d)


def face(local,name,d):
    x,y,z=local.T
    a=np.abs(x)
    main,ivory,dark,*_=d.palette
    if d.species=="fox":return fox_face(x,y,z,name,d)
    if d.species=="rabbit":return bunny_face(x,y,z,name,d)
    front=smooth(.123,.507,-y)
    panda=d.species=="redPanda"
    if panda:
        # Continuous blaze under a pointed auburn cap. The two crescents
        # above the eyes and the tear stripes leave each lens clear.
        cream=.066 if name=="Saffron" else .162 if name=="Jun" else .223
        tone=blend(main,dark,.14*smooth(.112,.492,z))
        outer=z+.157-.184*a-.126*smooth(.256,.56,a)
        cheek=smooth(.049,-.041,outer+(.04 if name=="Saffron" else 0))*smooth(.313,-.21,y)
        under=smooth(.4,.242,np.hypot(a,(z+.296)*.8))*front
        bridge=smooth(.034,-.008,a-.116-.081*smooth(.13,-.142,z))*smooth(.195,-.051,z)*front
        tone=blend(tone,ivory,np.maximum.reduce([cheek,under,bridge]))
        brow=spot(a,y,z,(.301,-.524,.186),(.167,.21,.094))*front
        brow=np.maximum(brow,spot(a,y,z,(.38,-.476,.16),(.108,.157,.075)))
        flare=spot(a,y,z,(.553,-.338,.071),(cream,.222,.126))
        tone=blend(tone,ivory,np.maximum(brow,.91*flare))
        eye=spot(a,y,z,(.288,-.529,-.018),(.171,.196,.135))
        line=.356+.528*(z+.087)
        tear=smooth(.096,.045,np.abs(a-line))*smooth(.062,-.068,z)*smooth(-.392,-.283,z)*front
        tear*=smooth(.717,.626,-y)
        tone=blend(tone,blend(main,dark,.374),np.maximum(.68*eye,tear))
    else:
        tone=blend(main,dark,.193*ticking(x,y,z)+.092*smooth(.171,.534,z))
        chin=smooth(-.082,-.171,z-.069*a)*smooth(.194,-.18,y)
        tone=blend(tone,ivory,np.maximum(chin,smooth(.794,.414,a)*smooth(.534,.704,-y)))
        # A single continuous angular eye mask, framed by pale fur.
        slope=.014-.124*smooth(.314,.742,a)+.042*np.cos(12*a)
        breadth=.157+.052*np.sin(a*6.81)
        zone=abs(z-slope)-breadth
        area=smooth(.143,.354,-y)*smooth(.059,.181,a)*smooth(.798,.499,a)
        frame=smooth(.121,.062,zone)*area
        tone=blend(tone,ivory,frame)
        band=smooth(.036,-.027,zone)*area
        band=np.maximum(band,smooth(.087,.012,np.abs(z-.021)+.025*a)*smooth(.32,.504,-y))
        tone=blend(tone,dark,band)
        wedge=smooth(.045,-.011,a-.026-.148*smooth(.073,.511,z))*smooth(.534,.369,z)*front
        tone=blend(tone,dark,wedge*.91)
        tone=blend(tone,ivory,smooth(.577,.764,-y)*smooth(-.014,-.138,z))
    _,radius,dep,height=bowl(a,y,z,d.ears,panda)
    rim=smooth(1.31,1.,radius)*smooth(.302,.479,z)*smooth(.264,.174,abs(dep))
    inner=blend(dark,main,.116 if panda else .251)
    inside=smooth(.808,.611,radius)*smooth(.034,-.058,dep)
    ear=blend(ivory,inner,inside)
    shade=smooth(.259,.541,height)*smooth(.011,.141,dep)
    ear=blend(ear,dark,shade*(.14 if panda else .769))
    return blend(tone,ear,rim)


def brush(t,name,d):
    main,ivory,dark,*_=d.palette
    if d.species=="redPanda":
        light=blend(main,rgb("FFE0A5"),.60 if name=="Jun" else .72 if name=="Cedar" else .525)
        deep=blend(main,dark,.122 if name=="Jun" else .264 if name=="Saffron" else .15)
        ring=np.sin(t*np.pi*12.5+.698)
        return blend(deep,light,smooth(-.409,.424,ring)*smooth(.005,.091,t))
    if d.species=="raccoon":
        ring=np.sin(t*np.pi*10.42+.344)
        gray=blend(main,ivory,.376)
        return blend(gray,dark,np.maximum(smooth(-.33,.34,ring),smooth(.853,.904,t)))
    if d.species=="rabbit":
        return blend(main,ivory,smooth(.012,.533,t))
    if name=="Sage":return blend(main,dark,smooth(.665,.855,t))
    if name=="Birch":return blend(dark,ivory,smooth(.693,.739,t))
    if name=="Radar":return blend(main,dark,smooth(.525,.727,t))
    return blend(blend(dark,main,.43*smooth(.032,.43,t)),ivory,smooth(.758,.807,t))


def fox_back(x,y,z,name,d):
    main,ivory,dark,*_=d.palette
    a=np.abs(x)
    breast=smooth(.055,-.035,np.maximum(a-.403+.267*abs(z-.862),y+.342-.041*np.cos(9*x)))
    belly=smooth(.765,.542,z+.047*np.cos(y*5))
    black_feet=smooth(.565,.47,z+.031*np.cos(7*y))
    if name=="Sage":
        russet=rgb("B9602C")
        cape=smooth(.735,.854,z-.167*smooth(.146,.725,-y)-.07*np.sin(4*y))
        color=blend(russet,main,cape)
        band=smooth(.265,.063,a)*smooth(.965,1.142,z)
        color=blend(color,dark,.17*ticking(x,y,z)*cape+.37*band)
        color=blend(color,ivory,np.maximum(breast,.717*belly))
        color=blend(color,russet,.73*black_feet)
        return blend(color,dark,.316*smooth(.304,.125,z))
    if name=="Rowan":
        spine=smooth(.283,.104,a+.052*np.sin(7*y))
        shoulders=smooth(.363,.123,abs(y+.269+.125*(z-.956)+.034*np.sin(7*x)))
        line=np.maximum(spine,shoulders)*smooth(.477,.736,z)
        color=blend(main,dark,.104*ticking(x,y,z)+.431*smooth(.647,.251,z))
        color=blend(color,dark,line*.975)
        color=blend(color,ivory,.664*breast)
        return blend(color,dark,smooth(.688,.554,z+.086*np.sin(6*y)))
    if name=="Birch":
        ink=smooth(.158,.058,np.abs(x-.077*np.sin(y*5.9))+.028*np.sin(18*y))*smooth(.922,1.19,z)
        saddle=smooth(.104,-.053,np.abs(y-.485+.13*np.cos(8*x))-.347)
        mantle=smooth(.857,1.01,z-.29*smooth(.161,.388,-x)+.078*np.sin(17*y))
        ink=np.maximum(ink,saddle*mantle)
        ink=np.maximum(ink,spot(x,y,z,(-.314,-.096,1.221),(.182,.171,.17)))
        color=blend(main,ivory,belly)
        color=blend(color,dark,ink)
        return blend(color,dark,smooth(.452,.342,z-.114*np.cos(6*y))*.93)
    # The dark bib and stocking markings of a bat-eared fox.
    cape=smooth(.713,1.147,z)
    color=blend(main,dark,.221*cape+.144*cape*ticking(x,y,z))
    color=blend(color,ivory,np.maximum(.617*belly,.846*breast))
    return blend(color,dark,smooth(.697,.558,z+.086*np.cos(5*y+.1)))


def fox_face(x,y,z,name,d):
    main,ivory,dark,*_=d.palette
    a=np.abs(x)
    front=smooth(.122,.443,-y)
    chin=smooth(.027,-.044,z+.159-.154*a-.052*np.sin(9*a))*smooth(.4,.031,y)
    cheeks=smooth(.03,-.016,z+.264-.313*a)*smooth(.22,-.062,y)
    eye=spot(a,y,z,(.284,-.514,-.004),(.216,.217,.156))
    bridge=smooth(.068,.004,abs(a-.174-.381*z))*front*smooth(.108,-.072,z)
    if name=="Sage":
        color=blend(main,dark,.144*ticking(x,y,z))
        side=smooth(.196,.428,a)*smooth(.127,-.056,z)
        color=blend(color,rgb("C8743D"),np.maximum(side,.62*smooth(.021,.369,y)))
        color=blend(color,ivory,np.maximum(chin,cheeks))
        tick=.354+z*.694
        drop=smooth(.069,.018,abs(a-tick))*front*smooth(.045,-.014,z)*smooth(-.359,-.142,z)
        color=blend(color,dark,np.maximum(drop,.7*bridge))
        brow=spot(a,y,z,(.296,-.512,.146),(.166,.156,.056))
        color=blend(color,ivory,brow)
    elif name=="Rowan":
        carbon=smooth(.662,.254,a+.07*z-.04*np.cos(14*z))*smooth(.143,-.301,y)
        color=blend(main,dark,np.maximum(.916*carbon,.92*eye))
        color=blend(color,dark,.463*smooth(.314,.136,a)*smooth(.051,.43,z))
        color=blend(color,ivory,.91*chin*smooth(.103,.248,a))
        color=blend(color,main,.94*spot(a,y,z,(.325,-.521,.179),(.16,.227,.063)))
        color=blend(color,main,.174*spot(x,y,z,(0,-.536,.241),(.065,.131,.115)))
        color=blend(color,rgb("574035"),smooth(.552,.84,-y)*smooth(.066,-.102,z))
    elif name=="Birch":
        seam=x+.188+.116*np.sin(7*z+.176)+.241*smooth(.167,.505,z)
        patch=smooth(.042,-.038,seam)*smooth(-.229,-.132,z+.107*a)*smooth(.14,-.107,y)
        temple=smooth(.37,.553,z+.184*x)*smooth(.112,.47,x)*smooth(.34,-.183,y)
        color=blend(main,dark,np.maximum(patch,temple))
        color=blend(color,ivory,chin)
        color=blend(color,dark,.87*spot(x,y,z,(.541,-.331,-.168),(.073,.173,.062)))
    else:
        color=blend(main,ivory,chin)
        mask=smooth(.066,.018,z+.082-.141*a)*smooth(-.304,-.169,z)*smooth(.064,.378,-y)
        mask=np.maximum(.85*mask,eye)
        color=blend(color,ivory,.95*spot(a,y,z,(.309,-.515,.157),(.202,.173,.113)))
        color=blend(color,dark,smooth(.715,.807,-y)*.984)
        color=blend(color,dark,mask)
        color=blend(color,main,.59*smooth(.11,.055,a)*front*smooth(.12,-.103,z))
    end,high,width,point,flare,lean,bend=d.ears
    t=np.clip((z-.235)/(high-.235),0,1)
    dx=a-.31-(end-.31)*t-lean*np.sin(t*np.pi)
    r=width+(point-width)*t+4*flare*t*(1-t)
    v=y-.02+.32*dx+bend*t
    s=dx-.31*v
    inside=smooth(.82,.606,np.abs(s)/r)*smooth(.32,.458,t)*smooth(.971,.831,t)*smooth(.033,-.046,v)\
         *smooth(-.338,-.186,v)*smooth(.241,.318,a)*smooth(.38,.567,z)
    edge=smooth(.348,.647,t)
    if name=="Sage":color=blend(color,rgb("AE5939"),smooth(.223,.477,t))
    rim=smooth(.21,.452,t)*smooth(.22,.33,a) if name=="Radar" else edge
    color=blend(color,dark,rim*(.517 if name=="Sage" else 1.))
    hue={"Sage":"D68E78","Rowan":"A36763","Radar":"DAB498","Birch":"E0ADA9"}[name]
    return blend(color,rgb(hue),inside)


def bunny_back(x,y,z,name,d):
    main,ivory,dark,*_=d.palette
    a=abs(x)
    under=smooth(.784,.48,z)
    socks=smooth(.289,.177,z)
    if name=="Freckles":
        # Herringbone stripe and two rising rows of flank spots.
        mark=smooth(.097,.056,a+.023*np.cos(y*31.))*smooth(.979,1.15,z)
        for yy,zz,r in [(.86,.718,.105),(.737,.542,.061),(.606,.812,.068),
                        (.419,.626,.063),(.323,.818,.046),(.187,.707,.052),
                        (.09,.865,.035),(-.066,.817,.041),(-.17,.942,.035),
                        (.679,.995,.082),(.456,1.027,.047),(.222,.99,.038)]:
            mark=np.maximum(mark,spot(a,y,z,(.523,yy,zz),(.295,r,r)))
        return blend(main,dark,mark)
    if name=="Pip":
        sable=blend(main,dark,.407*smooth(.897,1.236,z))
        bib=smooth(.027,-.031,np.maximum(a-.34+.239*abs(z-.83),y+.479))
        return blend(sable,ivory,np.maximum.reduce([socks,.81*under,bib]))
    if name=="Truffle":
        bars=np.sin(11*y+3.05*z+.361*np.sin(10*z+4*y)+1.95*smooth(-.051,.055,x))
        color=blend(main,dark,smooth(-.203,.151,bars))
        return blend(color,ivory,socks*np.where(x>0,.63,.27))
    bib=smooth(.07,-.019,y+.14+.09*np.sin(13*x)*np.cos(17*z))
    color=blend(main,dark,.186*smooth(.652,1.147,z))
    return blend(color,ivory,np.maximum.reduce([bib,.791*under,socks]))


def bunny_face(x,y,z,name,d):
    main,ivory,dark,*_=d.palette
    a=abs(x)
    front=smooth(.028,.465,-y)
    chin=smooth(.025,-.034,z+.087+.44*a*a)*front
    left,right,length=d.ears
    length=np.where(x>0,length,length-.045)
    _,inside=rabbit_ear(a,y,z,np.where(x>0,left,right),np.where(x>0,.054,.028),length)
    ear=smooth(.386,.581,z)*smooth(.113,.235,a)
    blush=spot(a,y,z,(.372,-.448,-.21),(.083,.152,.042))*front
    if name=="Freckles":
        eye=spot(a,y,z,(.336,-.512,-.026),(.18,.204,.194))
        cheek=spot(a,y,z,(.489,-.406,-.234),(.061,.169,.053))
        # Butterfly nose mark, with a small white space for the split lip.
        sweep=.181-.566*a
        wing=smooth(.126,.079,np.hypot((a-.122)*.964,z+sweep))*front
        wing*=smooth(.609,.568,-y)*smooth(.024,.127,a)
        mark=np.maximum.reduce([eye,cheek,ear,wing])
        color=blend(main,dark,mark)
        center=rgb("B5797E")
    elif name=="Truffle":
        seam=x+.078*z+.023*np.sin(17*z+3*y)
        split=smooth(.035,-.017,seam)
        pattern=split*(1-ear)+(1-split)*ear
        color=blend(main,dark,pattern)
        color=blend(color,ivory,np.maximum(chin,.92*smooth(.086,.027,a)*front*smooth(.133,-.103,z)))
        center=rgb("DA8375")
    elif name=="Pip":
        brow=.412*smooth(.173,.224,np.hypot(a-.322,z+.03))*spot(a,y,z,(.318,-.52,.004),(.235,.207,.236))
        amber=rgb("CD8E57")
        color=blend(main,dark,.345*smooth(-.161,.435,z))
        color=blend(color,amber,np.maximum(.692*brow,.461*smooth(.55,.728,a)))
        collar=smooth(.03,-.043,z+.23-.117*a)*smooth(.253,-.069,y)
        color=blend(color,ivory,np.maximum(chin,collar))
        color=blend(color,amber,ear*.38)
        center=rgb("D58981")
    else:
        # The warm facial disc shows through a pale shaggy mane.
        mask=np.hypot(a*1.023,z+.031)
        mane=smooth(.453,.584,mask+.029*np.cos(a*22.-z*16.))
        mane*=1-smooth(.439,.633,z)*smooth(.181,.24,a)
        color=blend(main,ivory,np.maximum(mane,chin))
        color=blend(color,dark,.49*smooth(.682,1.19,z))
        center=rgb("F7AF91")
    color=blend(color,rgb("EB8F83"),.226*blush)
    return blend(color,center,inside)
