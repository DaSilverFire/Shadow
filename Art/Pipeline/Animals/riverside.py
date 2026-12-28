"""0.4.1 • River animals, two dachshunds and four dog silhouettes.

Paint lives in the continuous rest surfaces. All gradients and markings
follow the original mesh, with no image maps tied to a camera or pose.
"""
import numpy as np

from pigments import blend, rgb, spot
from surface import bowl, smooth


names = (
    "Brook", "Skipper", "Kelp", "Noodle", "Pearl", "Churro",
    "Pretzel", "Schnitzel", "Flynn", "Onyx", "Skye", "Kodiak",
)


def designs(Design):
    return {
        "Brook": Design("Koda","otter","River otter","865038 FFE4B9 492B29 58321F FFBC80 67473E",
            (.139,.489,1.068,.777,.279),(.92,.028,.054,0),
            (11.37,(.187,.194,.17,.136,.092,.059,.041),0),
            (.58,.289,.132,.146,.44,.026,.018),1.12,"otter"),
        "Skipper": Design("Koda","otter","Sea otter","634137 EAD9BE 3D2726 482626 9FE7F9 50353A",
            (.174,.537,1.087,.768,.301),(1.022,.068,.062,.142),
            (9.47,(.237,.232,.212,.158,.128,.082,.049),.026),
            (.611,.322,.137,.162,.32,.018,.025),1.14,"otter"),
        "Kelp": Design("Koda","otter","Small-clawed otter","684D47 F6DAC0 352832 473134 9ADFD4 523941",
            (.133,.475,1.019,.765,.296),(.857,.04,.051,0),
            (10.78,(.192,.182,.14,.112,.071,.042),.012),
            (.554,.294,.122,.15,.395,.012,.021),1.04,"otter"),
        "Noodle": Design("Koda","ferret","Sable ferret","AC835D FFF2CE 402A2A 5E3823 FACF95 614342",
            (.085,.481,.902,.817,.196),(.706,.026,.009,0),
            (11.24,(.123,.142,.15,.142,.121,.098,.066),.034),
            (.459,.422,.174,.183,.48,.052,.029),.78,"ferret"),
        "Pearl": Design("Koda","ferret","Dark-eyed white ferret","F3E6D7 FFF9F1 CEBDBA 392C38 C6C7FA 978599",
            (.085,.508,.932,.804,.194),(.759,.032,.026,0),
            (10.72,(.125,.154,.16,.142,.119,.094,.06),.032),
            (.47,.389,.174,.183,.523,.043,.016),.804,"ferret"),
        "Churro": Design("Koda","ferret","Cinnamon ferret","CB8247 FFF0CF 8F4026 754129 F8BE8B 87483E",
            (.07,.469,.883,.811,.191),(.713,.019,.04,0),
            (10.36,(.114,.123,.143,.137,.103,.069),.023),
            (.433,.414,.158,.189,.474,.043,.026),.794,"ferret"),
        "Pretzel": Design("Frankie","dog","Long-haired dachshund","BA5330 FFA455 693124 593426 FBCB85 823D32",
            (.073,.532,.953,.925,.24),(1.026,.118,.031,.124),
            (9.71,(.097,.126,.136,.122,.104,.072,.038),.091),None,.977,"silk"),
        "Schnitzel": Design("Frankie","dog","Wire-haired dachshund","6A5449 E1AA70 382C2E 503128 E4BE83 48333A",
            (.076,.521,.978,.927,.276),(.997,.055,.025,.131),
            (9.13,(.113,.104,.103,.082,.063,.055,.034),.056),None,1.013,"wire"),
        "Flynn": Design("Bruno","dog","Whippet","A4A1A4 FFF4E5 625C6D 5D4438 BCCCF4 64596C",
            (.009,.467,.847,.97,.181),(.665,.089,-.084,0),
            (11.63,(.084,.078,.063,.049,.044,.031,.022),0),None,.714,"sighthound"),
        "Onyx": Design("Pepper","dog","Doberman","2B2932 CB6832 181A21 824927 F2AC78 4A3D42",
            (.028,.602,.914,.924,.213),(.916,.067,-.033,0),
            (10.77,(.105,.095,.091,.073,.05,.031,.027),0),None,.972,"velvet"),
        "Skye": Design("Pepper","dog","Australian shepherd","8598AE FFF8E6 2E3446 539DE1 95D7F5 59677F",
            (.132,.604,1.011,.838,.259),(1.014,.164,.078,.193),
            (6.72,(.124,.166,.189,.193,.172,.149,.133),.072),None,.987,"collie"),
        "Kodiak": Design("Pepper","dog","Newfoundland","51342C D79565 291C23 8B5626 FFBA91 412635",
            (.186,.637,1.067,.825,.307),(1.153,.179,.16,.198),
            (11.15,(.158,.196,.211,.223,.216,.177,.122),.053),None,1.276,"retriever")
    }


def merle(x,y,z):
    # Three layers of broad broken slate islands. All masks use the same
    # coordinate field, continuing around the far flank and over the ruff.
    u=x+.031*np.sin(21*y+12*z)
    v=y+.063*np.sin(17*z+3*x)
    f=np.cos(12*u+2.5*z)*np.sin(14*v-4*z)+.64*np.sin(18*z+8*v+u)
    small=.194*np.sin(39*u-13*v)*np.sin(47*z+v)
    return .37*smooth(.047,.27,f+small)+.63*smooth(.68,.96,f+small)


def coat(points,name,d):
    main,cream,dark,*_=d.palette
    x,y,z=points.T.copy()
    a=np.abs(x)
    preserve=smooth(.279,.736,z)
    front=smooth(-.14,-.512,y)
    rear=smooth(.07,.54,y)
    sock=smooth(.421,.312,z)
    bib=smooth(-.058,.047,.438-a-.34*np.abs(z-.88))*front
    if d.species in ("otter","ferret"):
        otter=d.species=="otter"
        # The waist is low and slightly longer than the forest animals.
        # Fade all contour changes out before reaching the paw cuffs.
        points[:,1]+=preserve*y*(.09 if otter else .145)
        # Keep the underside of the haunch on top of the floor in a sit.
        support=1-.94*rear*smooth(1.235,.84,z)
        points[:,2]-=preserve*(.088 if otter else .111)*(.92+.08*np.cos(y*4))*support
        points[:,0]*=1.-(.028 if otter else .128)*preserve*np.exp(-((y-.115)/.296)**2)
        shadow=smooth(.26,.72,y)*.324+.135*smooth(.96,1.18,z)
        result=blend(main,dark,shadow)
        if otter:
            breast=smooth(-.084,.071,-y-.488-.36*a+.024*np.cos(x*12))*smooth(.29,1.,z)
            if name=="Kelp": breast=np.maximum(breast,.78*bib)
            result=blend(result,cream,breast)
            if name=="Skipper":result=blend(result,cream,.37*smooth(.753,1.52,z)*front)
            paws=smooth(.334,.177,z)
            return blend(result,dark,.7*paws)
        # Dark socks wrap the knees, with a distinct bib under the chin.
        result=blend(result,cream,.76*bib+.11*smooth(1.25,.78,z))
        legs=smooth(.753,.44,z-.052*np.cos(y*6)-.16*rear)
        result=blend(result,dark,legs*(.29 if name=="Pearl" else .94))
        if name=="Churro":result=blend(result,cream,sock)
        return result
    if name=="Pretzel":
        result=blend(main,cream,.55*smooth(1.09,.399,z)+.4*bib)
        return blend(result,dark,.26*smooth(.99,1.323,z))
    if name=="Schnitzel":
        fleck=.087*np.sin(52*y+27*z)*np.cos(48*x+36*y)
        result=blend(main,dark,.43*smooth(.793,1.08,z)+fleck)
        result=blend(result,cream,np.maximum(.75*bib,.88*sock))
        return result
    if name=="Flynn":
        points[:,0]*=1-.179*preserve*np.exp(-((y-.042)/.298)**2)
        points[:,2]+=.151*preserve*np.exp(-((y-.027)/.412)**2)*smooth(1.267,.692,z)
        result=blend(main,dark,.19*smooth(.78,1.376,z))
        result=blend(result,cream,smooth(-.25,-.344,y+.074*np.cos(6*z+x)))
        return blend(result,cream,smooth(.576,.504,z+.072*np.sin(4*y)))
    if name=="Onyx":
        result=blend(main,dark,.42*smooth(.763,1.28,z))
        stripe=smooth(.045,-.045,np.abs(z-.595-.231*a)-.071)*smooth(.38,.257,a)*smooth(-.44,-.684,y)
        tan=np.maximum(smooth(.486,.392,z-.092*rear),stripe)
        return blend(result,cream,tan)
    if name=="Skye":
        result=blend(main,dark,merle(x,y,z))
        tan=rgb("D4813E")
        result=blend(result,tan,smooth(.641,.544,z))
        result=blend(result,cream,smooth(-.146,-.272,y+.093*np.cos(7*z+3*x)))
        return blend(result,cream,sock)
    # Deep chocolate coat with one small star of cream on the chest.
    rough=.018*np.sin(19*z+11*x)*np.cos(13*y)
    points[:,0]*=1+rough*preserve
    result=blend(main,dark,.48*smooth(.67,.424,z)+.17*rear+.092*np.sin(9*y+7*x)*front)
    return blend(result,rgb("FFE7B6"),smooth(-.04,.04,.227-a-.79*np.abs(z-.742))*smooth(-.566,-.747,y))


def face(points,name,d):
    main,cream,dark,*_=d.palette
    x,y,z=points.T
    a=np.abs(x)
    front=smooth(-.104,-.451,y)
    muzzle=smooth(.043,-.032,z+.141+.147*a-.15*np.exp(-((a-.23)/.236)**2))*front
    if d.species in ("otter","ferret"):
        if d.species=="otter":
            # A pale double cushion around the nose, a contrasting chin,
            # then the small fan of whisker-root freckles on each cheek.
            milk=smooth(.055,-.042,z+.143+.137*a-.128*smooth(.256,.555,a))
            if name=="Skipper":
                tone=blend(main,cream,.923*smooth(.124,-.259,y)+.058*np.cos(9*x+3*z))
                cheek=spot(a,y,z,(.303,-.578,.031),(.212,.36,.128))
                tone=blend(tone,main,.34*cheek)
            else:
                tone=blend(main,dark,.217*smooth(-.15,.426,z))
            bib=np.maximum(muzzle,milk*smooth(.217,-.354,y))
            tone=blend(tone,cream,bib)
            for h,k in ((.20,-.215),(.25,-.255),(.178,-.307)):
                fleck=smooth(.033,.006,np.hypot(a-h,z-k))*front
                tone=blend(tone,dark,.68*fleck)
        else:
            tone=blend(main,cream,smooth(.138,-.429,y))
            # The pale stripe runs between two separate curved eye patches.
            if name!="Pearl":
                edge=.205-.69*(a-.312)**2-.48*np.maximum(.17-a,0)
                mask=smooth(.061,-.018,np.abs(z-.016+.038*np.cos(7*a))-edge)
                mask*=smooth(.046,.166,a+.084*z)*smooth(.115,-.273,y)
                if name=="Churro": mask*=.83
                tone=blend(tone,dark,mask)
                tone=blend(tone,cream,smooth(.109,.06,a+.24*(z-.20))*front)
            tone=blend(tone,cream,muzzle)
        _,r,v,h=bowl(a,y,z,d.ears,False)
        zone=smooth(.02,.23,z)*smooth(.28,.414,a)
        tone=blend(tone,dark,.53*zone*smooth(1.28,.83,r))
        ear=smooth(.812,.575,r)*zone*smooth(.004,-.064,v)
        dye=rgb("D68B82") if d.species=="ferret" else rgb("815244")
        return blend(tone,dye,ear)
    brow=spot(a,y,z,(.302,-.524,.215),(.104,.203,.057))*front
    if name=="Schnitzel":
        beard=smooth(.044,-.023,z+.171+.092*a)*front
        fleck=.079*np.sin(51*x+15*z)*np.cos(36*y-16*z)
        tone=blend(main,dark,.29+fleck+.31*smooth(.005,.41,z))
        return blend(tone,cream,np.maximum(.82*beard,brow)+.053*fleck)
    if name=="Pretzel":
        return blend(main,cream,.53*muzzle+.37*brow)
    if name=="Flynn":
        stripe=smooth(.026,-.017,a-.078-.188*smooth(.266,-.27,z)+.04*np.sin(7*z))*front
        tone=blend(main,dark,.27*smooth(-.351,.487,z))
        return blend(tone,cream,np.maximum(stripe,muzzle))
    if name=="Onyx":
        point=smooth(.065,-.039,z+.153+.24*a)*front
        tan=spot(a,y,z,(.441,-.452,-.226),(.146,.245,.125))
        return blend(main,cream,np.maximum.reduce([brow,point,tan]))
    if name=="Skye":
        tone=blend(main,dark,merle(x,y,z))
        tone=blend(tone,dark,smooth(.003,.112,x+.142*z-.21)*front)
        tone=blend(tone,rgb("CD783B"),np.maximum(brow,spot(a,y,z,(.482,-.44,-.169),(.168,.24,.153))))
        stripe=smooth(.026,-.027,a-.148-.187*smooth(.094,-.17,z)-.055*np.sin(8*z+x))*front
        return blend(tone,cream,np.maximum(stripe,muzzle))
    return blend(blend(main,dark,.45*muzzle),cream,.264*brow)


def ear(px,name,d):
    base,milk,dark,*_=d.palette
    x,y,z=px.T.copy()
    sign=np.sign(x)
    tip=smooth(1.96,1.088,z)
    a=np.abs(x)
    if name in ("Pretzel","Schnitzel","Kodiak"):
        silky=name=="Pretzel"
        rough=name=="Schnitzel"
        wave=np.sin(24*y+11*z)+.53*np.sin(35*x-8*z)
        px[:,0]+=sign*tip*(.044+.021*wave if silky else .019 if rough else .058+.009*wave)
        px[:,2]-=tip*(.012+.018*wave if silky else -.057 if rough else .099+.021*wave)
        px[:,1]+=(y+.78)*tip*(.149 if silky else -.115 if rough else .232)
        return blend(base,dark,.391+(.33 if silky else .24)*tip+.06*wave)
    if name=="Flynn":
        # Fold the rose ear outward, letting the swept-back tips lift.
        fan=smooth(.326,.818,a)
        px[:,0]-=sign*.099*fan
        px[:,1]+=.083*fan
        px[:,2]-=.059+.065*fan
        return blend(dark,base,smooth(-.853,-.584,y))
    if name=="Onyx":
        px[:,1]-=.15*tip
        px[:,0]-=.063*sign*tip
        px[:,2]+=.164*tip
        return blend(base,dark,.19+.58*tip)
    px[:,1]-=.141*tip
    px[:,0]-=.039*sign*tip
    px[:,2]+=.213*tip
    return blend(dark,base,merle(x,y,z)*.66)


def tail(t,name,d):
    main,cream,dark,*_=d.palette
    if d.species=="otter":
        return blend(main,dark,.21+.56*smooth(.345,.92,t))
    if d.species=="ferret":
        return blend(main,dark,smooth(.117,.689,t)*(.23 if name=="Pearl" else .96))
    if name in ("Pretzel","Schnitzel"):
        return blend(main,cream,.435*smooth(.395,.824,t))
    if name=="Flynn":return blend(main,cream,smooth(.693,.717,t))
    if name=="Skye":return blend(dark,cream,smooth(.454,.718,t))
    return blend(main,dark,.286+.52*t)
