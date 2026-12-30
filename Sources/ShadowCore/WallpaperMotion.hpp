#pragma once
#include "Acting.hpp"
#include "Model.hpp"

// The scene owns the sheet, the crossing and the camera. Everything here
// is relative to its anchor, including the poses on the far side of a fold.
namespace shadow::wallpaper {

inline bool active(const SCRoamFrame &f) {
    return f.move==SCRoamDive || f.move==SCRoamEmerge;
}

inline double bell(double u,double a,double b,double c) {
    return ramp(a,b,u)*(1.-ramp(b,c,u));
}

// Send a kink down the tail, without interpolating endpoints through the
// cat. Each link turns from its standing direction toward the paper. Its
// original length, including the short fur-bearing end of a bobtail, stays.
inline void curl(Pose &p, const SCModel &m, double u, double sign, bool in) {
    const bool plume=m.species==SCSpeciesRedPanda || m.species==SCSpeciesFox ||
                     m.species==SCSpeciesSquirrel || m.species==SCSpeciesSkunk;
    const double span=std::clamp(m.tailLength,1,tailJoints);
    const double spring=plume?.79:span<5?.58:1.;
    const double amount=std::clamp(span/8.,0.,1.);
    const double low=in?0.:13.*amount*bell(u,.55,.757,.942);
    // The entering tail follows the back down. Align each link with the
    // floor progressively, leaving clearance for the thicker plumes.
    const double flatten=in?ramp(.38,.552,u):0.;
    const double turn=in?ramp(.417,.70,u):0.;
    const double clearance=plume?.39:m.dog?.295:.212;
    const double above=std::max(0.,p.hip.z+p.tailRoot.z-clearance-.032);
    V3 raw{},chain{};
    for(int i=0;i<tailJoints;++i) {
        const double k=std::min(1.,(i+1.)/span);
        // Lead from the tail root. Unroll along the wall before the
        // last tuft catches on the lip, then give it a little snap.
        const double t=u-(in?.102:.093)*k;
        const double fold=in?ramp(.266,.545,t):1.-ramp(.609,.905,t);
        const double wave=in ? bell(t,.23,.296,.381)-.52*bell(t,.34,.443,.515)
                                  +.52*bell(t,.566,.673,.735)-.51*bell(t,.699,.749,.826)
                              : bell(t,.561,.669,.756)-.66*bell(t,.674,.786,.859)
                                  +.36*bell(t,.769,.845,.904);
        const double flick=(in?1.:-1.)*wave*k*spring;
        const double wriggle=in ? bell(t,.421,.542,.622)-bell(t,.539,.641,.723)
                                : bell(t,.544,.623,.738)-bell(t,.662,.76,.849);
        const double trail=sign*spring*wriggle*(in?11.:5.+3.*k);
        // Keep the target of the shortest arc stationary. On a curled
        // husky tip the moving target could cross the antipode and change
        // the bend axis mid-stride. Apply the travelling flick afterwards.
        const double z=.026+.232*k*k;
        const double x=sign*.105*k;
        const V3 vector=p.tail[i]-raw;
        raw=p.tail[i];
        const V3 target{std::sin(x)*std::cos(z),std::cos(x)*std::cos(z),std::sin(z)};
        const auto q=between(vector,target);
        const Turn half{1.+fold*(q.w-1.),q.x*fold,q.y*fold,q.z*fold};
        const double n=std::sqrt(half.w*half.w+half.x*half.x+half.y*half.y+half.z*half.z);
        const Turn bent{half.w/n,half.x/n,half.y/n,half.z/n};
        const double kick=flick*(14.+(in?11.:8.)*fold);
        // After the hips clear the corner sweep the trailing links low,
        // then draw a hook around the haunch, tip last. The arc shortens
        // in projection without shrinking any bone or its coat.
        const double draw=in?ramp(.597,.888,t):0.;
        // On return keep a low hook on the camera side of the haunch.
        // Unwind from the base out, with the last few links still curved
        // until the tip has cleared the corner and can safely rise.
        const double unroll=in?0.:1.-ramp(.624,.905,t);
        const double around=sign*amount*(in?draw*(29.+207.*k):-unroll*(40.+117.*k));
        const double dip=in?fold*(9.+7.*k-11.*draw)-12.*k*k*bell(t,.56,.69,.769):low;
        // The tip catches for a beat while the tail root is being
        // pulled through. Carry the curve along the chain before the
        // last turn around the haunch.
        const double tip=in ? spring*amount*bell(u,.414,.582,.724)*
            (47.*ramp(.615,1.,k)-12.*bell(k,.25,.54,.84)) : 0.;
        const auto rot=matrix(turnBy(kick-dip+tip,sign*kick*.42,-sign*kick*.69+trail+around)*bent);
        V3 along=rot*vector;
        if (flatten>0.) {
            const double lengthHere=length(vector);
            const double at=std::clamp((i+.5)/span,0.,1.);
            const double arc=sign*(.42*turn-draw*(.42+3.67*at)+.13*wave);
            const double z=std::clamp(-above*(1.-at)*2./span+.013*wave*at,
                                       -.76*lengthHere,.76*lengthHere);
            const double horiz=std::sqrt(std::max(0.,lengthHere*lengthHere-z*z));
            const V3 target{horiz*std::sin(arc),horiz*std::cos(arc),z};
            const auto mix=along*(1.-flatten)+target*flatten;
            const double norm=length(mix);
            if (norm>1.e-5) along=mix*(lengthHere/norm);
        }
        chain=chain+along;
        p.tail[i]=chain;
    }
}

// A stride is measured along the wall's normal. During stance the paw
// travels back exactly as far as the shoulders advance. During swing the
// eased reach has zero velocity relative to the floor at both contacts.
struct Step {
    double back, high, pitch;
    static Step crawl(double distance,double offset,double stride) {
        const double repeat=distance/stride+offset;
        const double t=repeat-std::floor(repeat);
        const double swing=std::clamp((t-.435)/.565,0.,1.);
        const double lift=std::sin(pi*swing);
        const double high=lift*lift;
        return {stride*(t-.2175-ramp(0,1,swing)),high,high*(1.-2.*swing)};
    }
};

// Convert a placement in display-size units back to a forward reach in
// the current rig. Using the actual view yaw stops the outside pad from
// skating during the turn. Blend out at nearly front-on camera angles.
inline double contact(double goal,double root,double x,double yaw,double fallback) {
    const double sn=std::sin(yaw),cs=std::cos(yaw);
    const double blend=ramp(.52,.88,sn);
    const double reach=(x*cs-(goal-root)/spanFor(1.))/std::max(.52,sn);
    return mix(fallback,std::clamp(reach,-1.39,1.04),blend);
}

// A pad can stay on the corner while the shoulder moves. Use the two
// measured limb lengths for the elbow arc instead of stretching the wrist
// through a linear interpolation. The elbow folds toward the chest.
inline void bend(Leg &leg,const Skeleton &r,int i,double amount) {
    if (amount<=0 || r.arm[i]<0 || r.forearm[i]<0) return;
    const V3 line=leg.paw-leg.root;
    const double dist=length(line);
    if (dist<.02) return;
    const V3 along=line*(1./dist);
    V3 crease{i?-.17:.17,-along.z,along.y};
    crease=crease-along*dot(crease,along);
    const double norm=length(crease);
    if (norm<.001) return;
    const double a=r.length[r.arm[i]], b=r.length[r.forearm[i]];
    const double x=std::clamp((dist*dist+a*a-b*b)/(2.*dist),.31*dist,.69*dist);
    const double h=std::sqrt(std::max(.0025,a*a-x*x));
    const V3 joint=leg.root+along*x+crease*(h/norm);
    leg.bend=leg.bend+(joint-leg.bend)*amount;
}

// Enter through a bottom corner. d is measured inward from the side seam
// and v upward from the floor of the display, both in pet sizes. The near
// paw finds the lip at d=.080 and raises it to d=.370, v=.550. Its mate
// remains on the floor while the body recoils and the elbow rotates.
inline Pose enter(const SCModel &m,const SCRoamFrame &frame,double u,double sign) {
    const auto motion=sc_roam_paper(frame);
    const double dx=sign*motion.dx, angle=sign*frame.yaw;
    const double forward=std::sin(angle), across=std::cos(angle);
    const bool small=m.species==SCSpeciesHamster || m.species==SCSpeciesGuineaPig;
    const bool low=m.species==SCSpeciesOtter || m.species==SCSpeciesFerret;
    const bool longEars=m.species==SCSpeciesRabbit;
    const bool heavy=m.species==SCSpeciesBear||m.species==SCSpeciesRedPanda;
    const double agility=small?.77:heavy?.89:low?.91:1.;
    const double step=ramp(.003,.038,u)*(1.-ramp(.11,.17,u));
    const double foot=tau*dx/.437;
    const double sniff=bell(u,.026,.101,.142)+.73*bell(u,.117,.157,.198);
    const double lowReach=bell(u,.111,.203,.275);
    const double hook=ramp(.204,.335,u);
    const double brace=hook*(1.-ramp(.38,.46,u));
    const double recoil=bell(u,.218,.316,.399);
    const double catchIt=bell(u,.189,.221,.264);
    const double underneath=ramp(.298,.422,u);
    const double crawl=ramp(.376,.481,u)*(1.-ramp(.655,.781,u));
    const double shoulders=ramp(.313,.441,u);
    const double tuck=ramp(.494,.674,u);
    const double haunch=bell(u,.382,.479,.597);
    const double effort=bell(u,.405,.504,.637);
    const double push=bell(u,.478,.539,.596)-.87*bell(u,.537,.615,.692)+.48*bell(u,.614,.693,.763);
    const double bow=agility*(.068*step*std::cos(2.*foot)+.026*crawl*std::sin(17.*pi*u));
    const double roll=sign*agility*(std::sin(foot+.31)*step+.93*push);
    Pose p=m.at(SCDuck,0.,false);
    const Pose folded=m.at(SCDuck,.284,false);
    p.offset=p.pivot=p.turn={};
    // Shift the center of weight onto the supporting side, pause against
    // the tension, then pass the low shoulder beneath the raised wrist.
    p.shiftChest((folded.chest-p.chest)*shoulders+
        V3{.071*roll+sign*(.077*brace-.051*lowReach),-.251*lowReach+.071*recoil-.132*effort,
           bow-.08*sniff-.182*lowReach+.028*recoil-.069*shoulders-.017*effort});
    p.shiftHip((folded.hip-p.hip)*tuck+
        V3{-.063*step*roll+.137*sign*push,.071*lowReach+.057*haunch-.104*tuck,
           -.62*bow-.087*lowReach+.082*haunch-.036*tuck-.038*std::abs(push)});
    p.back=p.back+(folded.back-p.back)*(.53*shoulders+.47*tuck);
    p.back.x+=.046*roll;
    p.back.z+=.105*haunch-.065*lowReach+.046*effort;
    p.bodyTwist+=8.1*roll+sign*(13.*brace-7.8*lowReach);
    p.haunchTwist-=sign*(12.7*push+4.5*brace);
    // Lead with the shoulders. The planted near hind foot pushes the
    // hips forward in a second beat while the belly stays on the floor.
    const double belly=ramp(.322,.415,u);
    const double sink=ramp(.461,.608,u);
    const double shove=bell(u,.414,.518,.595);
    const double trail=bell(u,.526,.625,.744);
    const double sternum=.631+(low?.022:0.)-.014*shove+.009*push;
    const double pelvis=.817-.175*sink+(low?.03:0.)+.020*shove-.016*trail;
    p.shiftChest(V3{-sign*.071*belly*(.76+.24*push),-.041*belly,
                    (sternum-p.chest.z)*belly});
    p.shiftHip({.044*sign*(shove-trail),-.096*shove-.065*sink,
                (pelvis-p.hip.z)*belly});
    p.back.z=mix(p.back.z,.023+.022*shove+(low?.114:0.),belly);
    p.bodyTwist+=sign*(4.*shove-3.5*trail);
    p.haunchTwist+=sign*(8.*shove-6.*trail);
    const double snout=m.dog?.70:small?.81:1.;
    const double stretch=bell(u,.377,.476,.628);
    // The chin leads behind the paper. Stay tucked for a distinct beat
    // before turning away, and keep long muzzles clear of the boundary.
    const double dip=ramp(.304,.418,u)*(1.-ramp(.516,.668,u));
    const double turnAway=ramp(.474,.615,u);
    const double space=m.dog?.097:heavy?.057:.032;
    // Leave enough room below the chin for the longer muzzle and hanging
    // ears of a hound. The short-legged rigs have the lowest crowns.
    const double drop=m.earDrop*(1.-ramp(1.55,1.83,m.earCrown));
    const double clearance=m.species==SCSpeciesDog?.121+.092*drop:
                           longEars?.122:m.dog?.09:.024;
    const bool hound=m.species==SCSpeciesDog;
    const bool muzzle=m.species==SCSpeciesFox || m.species==SCSpeciesWolf;
    const double reserve=hound?.061+.13*drop:muzzle?.124:low?.045:0.;
    const double pause=ramp(.072,.14,u)*(1.-ramp(.231,.291,u));
    const double duck=ramp(.397,.49,u);
    const double back=hound?.149+.063*drop:m.dog?.039:.058;
    p.head=p.head+(folded.head-p.head)*underneath;
    p.head=p.head+V3{sign*(.078*lowReach+.126*brace+.113*stretch)+.033*roll+sign*(.106+.086*m.earDrop)*turnAway,
                      .312*recoil-snout*(.088*sniff+.121*lowReach+.164*stretch+.092*underneath)
                      +space*(.67*sniff+.84*lowReach)+(.203+space)*turnAway-.045*dip
                      +reserve*pause+back*duck+.131*turnAway,
                      .45*bow-.122*sniff-.274*lowReach-.021*catchIt+.038*underneath+.012*push+(clearance-.092)*dip};
    p.face.x=mix(p.face.x,folded.face.x,underneath)+10.3*sniff+17.6*lowReach+7.7*recoil
             -7.6*stretch+2.7*push+(m.dog?24.:29.)*dip;
    p.face.y+=sign*(9.6*lowReach-16.*brace+5.8*push)-4.*roll;
    p.face.z=mix(p.face.z,sign*(17.+10.*turnAway),underneath)+sign*(-19.*lowReach-26.*recoil+8.4*stretch);
    p.squeeze+=.038*lowReach+.095*underneath+.026*stretch+.026*dip;
    // The nose points into the opening, with the chin nearly parallel
    // to the floor. Long muzzles turn earlier for extra room at the seam.
    const double chin=ramp(.326,.409,u);
    const double reach=ramp(.390,.568,u);
    const double sideRoom=hound?.13+.13*drop:low||muzzle?.131:m.dog?.071:.025;
    p.head.x=mix(p.head.x,sign*(-.129+.14*turnAway-.038*push),chin);
    p.head.y=mix(p.head.y,-.965+.18*reach+sideRoom+(.187+(hound||longEars?.18:small?.103:low?.055:m.dog?.036:.125))*turnAway-.051*shove,chin);
    p.head.z=mix(p.head.z,.637+clearance*.79+(low?.106:0.)+.015*std::cos(35.*u),chin);
    p.face.x=mix(p.face.x,4.9+2.6*shove-2.2*trail,chin);
    p.face.y=mix(p.face.y,sign*(-8.8+6.*push),chin);
    p.face.z=mix(p.face.z,sign*(6.+22.*reach),chin);
    p.jaw*=1.-ramp(.117,.186,u);
    p.gaze.x=std::clamp(sign*(.34*sniff+.89*catchIt-.37*push),-1.,1.);
    p.gaze.y=std::clamp(-.52*sniff-.86*lowReach-.75*recoil+.43*stretch,-1.,1.);
    p.gaze.z=.64*lowReach+.83*recoil;

    // The walk, stop and two short scrabbling steps are clocked by the
    // distance actually covered. A final hind kick folds under a still hip.
    const double walk=ramp(.001,.026,u);
    const double travel=std::max(0.,dx-.259);
    for(int i=0;i<2;++i) {
        const double side=i?-1.:1.;
        const bool near=side!=sign;
        const double t=u-(near?0.:.022);
        const double flatten=ramp(.255,.352,t);
        const double listen=bell(t,.143,.199,.255)-.64*bell(t,.195,.247,.308);
        const double hinge=(1.-.32*m.earFold)*(m.earDrop>.58?-.46:1.);
        const double flat=longEars?-57.:low?-39.:-49.;
        p.ears[i].x+=hinge*(flat*flatten+12.*listen+3.1*push);
        p.ears[i].y-=side*(10.*flatten+6.4*listen);
        p.ears[i].z+=side*hinge*(17.*flatten-9.*listen)-sign*5.*sniff;
        const double flattenMore=ramp(.321,.395,t);
        if (m.earDrop<.58) {
            p.ears[i].x-=hinge*(longEars?21.:19.)*flattenMore;
            p.ears[i].y-=side*9.*flattenMore;
        }
        p.blink[i]=std::clamp(.52*bell(t,.186,.211,.242)+ramp(.321,.382,t)*(1.-ramp(.46,.556,t)),0.,1.);

        const auto stroke=Step::crawl(travel,near?.365:.864,.295);
        const double pass=near?bell(u,.37,.445,.529):bell(u,.337,.405,.498);
        const double off=near?bell(u,.03,.071,.107):bell(u,.002,.037,.082);
        const double down=near?bell(u,.104,.146,.195):bell(u,.084,.121,.157);
        const double x=side*(.046*off+.026*down+.051*pass+(near?.079*brace+.194*bell(u,.372,.438,.527):0.));
        auto &arm=p.legs[i];
        const double goal=near?.137+.377*ramp(.029,.107,u)+.346*ramp(.104,.197,u)-.29*hook
                              :.181+.181*ramp(.002,.082,u)+.193*ramp(.084,.157,u);
        const double onFloor=contact(goal,dx,sign*(arm.paw.x+x),angle,arm.paw.y);
        const double under=arm.paw.y-.39*shoulders-(near?.337:.22)*pass+.73*stroke.back/spanFor(1.);
        const double release=near?ramp(.374,.46,u):ramp(.329,.47,u);
        const double y=mix(mix(arm.paw.y,onFloor,walk),under,release);
        double h=arm.paw.z+agility*(.209*off+.146*down+.135*pass+.126*stroke.high*crawl);
        if(near) {
            // Correct for the camera's depth and the pull toward the floor.
            // The grip stays with the lifting point even as the chest turns.
            const double height=((.55-.38+motion.dy)/spanFor(1.)
                                  -(sign*(arm.paw.x+x)*forward+y*across)*depth)/upright;
            h=mix(h,std::clamp(height,.63,.89),brace)+.027*bell(u,.301,.328,.356);
        }
        p.shiftPaw(i,{x,y-arm.paw.y,h-arm.paw.z});
        arm.toe.x+=-11.*off-8.*down-15.*pass+8.*crawl*stroke.pitch;
        if(near) {
            arm.toe.x-=53.*brace-22.*bell(u,.278,.349,.413);
            arm.toe.z+=side*(18.*brace-6.*catchIt);
            bend(arm,m.rig,i,.94*ramp(.1,.189,u)*(1.-ramp(.387,.508,u)));
        }
        const int j=i+2;
        auto &rear=p.legs[j];
        const auto cycle=Step::crawl(travel,near?.13:.633,.295);
        const double last=bell(t,.545,.615,.711);
        const double kick=near?bell(u,.002,.054,.084)+.65*bell(u,.12,.156,.193):bell(u,.039,.095,.15);
        const double plant=near?-.15+.276*ramp(.002,.084,u)+.059*ramp(.12,.193,u)
                               :-.182+.375*ramp(.039,.15,u);
        const double out=side*(.026*kick+.041*last+.049*cycle.high*crawl);
        const double stop=contact(plant,dx,sign*(rear.paw.x+out),angle,rear.paw.y);
        const double stepping=rear.paw.y-.231*tuck+.11*last+cycle.back/spanFor(1.);
        const double drive=mix(mix(rear.paw.y,stop,walk),stepping,ramp(.332,.468,u));
        p.shiftPaw(j,{out,drive-rear.paw.y,agility*(.164*kick+.14*cycle.high*crawl+.112*last)});
        rear.toe.x+=-7.*kick-12.*last+13.*cycle.pitch*crawl;
        const double draw=ramp(.321,.411,u);
        const double lift=near?bell(u,.536,.595,.654):bell(u,.391,.449,.508);
        const double progress=near?ramp(.536,.654,u):ramp(.391,.508,u);
        const double plantX=near?.185+.246*progress:.193+.155*progress;
        const double width=side*(.361+.114*lift+.055*(near?shove:trail));
        const double pinned=contact(plantX,dx,sign*width,angle,.414);
        const double retreat=ramp(.587,.716,u);
        const double sweep=mix(pinned,.30+.067*push,retreat);
        const V3 pad{width,sweep,.164+.144*lift};
        p.shiftPaw(j,(pad-rear.paw)*draw);
        rear.toe.x=mix(rear.toe.x,-21.*lift,draw);
        rear.toe.z+=side*9.*draw;
        rear.bend.x+=side*(.135+.039*lift)*draw;
        rear.bend.y-=draw*(.135+.08*lift);
        rear.bend.z+=draw*(.073+.039*lift);
        rear.hock.y+=draw*(.113-.056*lift);
        rear.hock.z-=draw*.031;
    }
    curl(p,m,u,sign,true);
    return p;
}

// Emerge from behind the sheet. Present the face level with the opening,
// look both ways, then put one paw outside before uncoiling the back.
inline Pose emerge(const SCModel &m,const SCRoamFrame &f,double u,double sign) {
    const bool tiny=m.species==SCSpeciesHamster || m.species==SCSpeciesGuineaPig;
    const bool heavy=m.species==SCSpeciesBear || m.species==SCSpeciesRedPanda;
    const bool spring=m.species==SCSpeciesRabbit || m.species==SCSpeciesSquirrel;
    const bool snout=m.species==SCSpeciesWolf || m.species==SCSpeciesDog || m.species==SCSpeciesFox;
    const double reach=tiny?.79:heavy?.9:spring?.94:1.;
    const double nose=snout?.8:tiny?.85:1.;
    const double dx=sign*sc_roam_paper(f).dx;
    const double stride=.362;
    const double distance=std::max(0.,stride-dx);
    const double chestDown=1.-ramp(.209,.633,u);
    const double rearDown=1.-ramp(.543,.803,u);
    const double headDown=1.-ramp(.122,.306,u);
    const double peek=ramp(.139,.289,u)*(1.-ramp(.482,.665,u));
    const double push=bell(u,.163,.292,.552);
    const double land=bell(u,.523,.617,.714)+.65*bell(u,.644,.722,.79);
    const double settle=bell(u,.731,.826,.912)-.49*bell(u,.834,.902,.982);
    const double peekTurn=bell(u,.228,.316,.412)-.71*bell(u,.356,.441,.537);
    const double look=bell(u,.186,.3,.354)-.83*bell(u,.325,.406,.536);
    const double earsUp=bell(u,.379,.42,.462)-.41*bell(u,.437,.475,.526);
    const double climb=bell(u,.495,.65,.805);
    const double beat=tau*distance/stride;
    const double rock=sign*std::sin(beat+.74)*(.76*climb);
    const double wiggle=bell(u,.545,.628,.716)-.73*bell(u,.643,.731,.827);
    const double bounce=reach*.033*climb*std::cos(2.*beat);
    Pose p=m.at(SCDuck,0.,false);
    const Pose duck=m.at(SCDuck,.284,false);
    p.offset=p.pivot=p.turn={};
    p.shiftHip((duck.hip-p.hip)*rearDown+V3{.109*sign*wiggle-.058*rock,-.056*climb,
                                           -.061*settle+.04*std::abs(wiggle)-bounce});
    p.shiftChest((duck.chest-p.chest)*chestDown+V3{.059*rock-sign*.064*peek,-.097*push-.069*peek,
                     bounce+.119*peek-.071*land-.097*settle});
    p.back=p.back+(duck.back-p.back)*(.51*chestDown+.49*rearDown);
    p.back.z+=.094*(chestDown-rearDown)+.049*climb;
    p.back.x+=.039*sign*wiggle;
    p.bodyTwist+=8.*rock-3.8*sign*wiggle;
    p.haunchTwist-=8.*rock+12.3*sign*wiggle;
    p.head=p.head+(duck.head-p.head)*headDown;
    p.head=p.head+V3{.044*rock-sign*(.136*peek+.046*peekTurn),
                      -nose*(.151*chestDown+.178*peek+.093*push),
                      .41*bounce+.051*peek-.081*land-.116*settle+.116*headDown};
    p.face.x=mix(p.face.x,duck.face.x,headDown)+7.6*push*headDown-7.*peek+6.6*land+3.4*settle;
    p.face.y=mix(p.face.y,duck.face.y,headDown)+sign*(-4.8*wiggle+10.1*peekTurn-7.*settle)-4.6*rock;
    const double forward=std::clamp(-f.yaw*degrees,-67.,67.);
    p.face.z=mix(mix(p.face.z,0.,headDown),forward+sign*4.*peekTurn,peek)+sign*8.3*settle+3.7*rock;
    p.squeeze+=.051*chestDown+.032*land-.023*peek+.016*settle;
    const double glance=look-.31*land;
    p.gaze.x=std::clamp(mix(p.gaze.x,0.,peek)+sign*.78*glance,-1.,1.);
    p.gaze.y=std::clamp(p.gaze.y-.45*land+.39*peek,-1.,1.);
    p.gaze.z=std::max(p.gaze.z,.84*std::abs(glance)+.13*peek);
    if (peek>0.) {
        const auto alert=m.at(SCPeek,.259+.087*ramp(.25,.5,u),false);
        p.head.z=mix(p.head.z,alert.head.z,.38*peek);
        p.face.x=mix(p.face.x,alert.face.x,.31*peek);
        for (int i=0;i<2;++i) p.ears[i]=p.ears[i]+alert.ears[i]*(.36*peek);
    }
    p.jaw=std::max(p.jaw*(1.-chestDown),(snout?.34:.17)*bell(u,.743,.832,.981));

    for (int i=0;i<2;++i) {
        const double side=i?-1.:1.;
        const bool near=side==sign;
        const double t=u-(near?0.:.027);
        const double press=1.-ramp(.348,.615,t);
        const double recoil=bell(t,.455,.587,.679)-.49*bell(t,.598,.684,.765);
        const double hinge=(1.-.35*m.earFold)*(m.earDrop>.58?-.52:1.);
        const double flick=earsUp*(near?1.:-.25);
        p.ears[i].x+=hinge*((spring?-38.:-32.)*press+14.6*recoil+18.4*flick-6.*settle+3.*rock);
        p.ears[i].y-=side*(11.2*press+5.3*recoil-7.7*flick);
        p.ears[i].z+=side*hinge*(13.*press+5.*recoil+11.7*flick)-sign*6.3*glance;
        p.blink[i]=std::clamp(1.-ramp(.132,.241,t)+.99*bell(t,.755,.82,.913),0.,1.);
        const double lead=near?0.:.086;
        const double reachOut=bell(u,.435+lead,.529+lead,.628+lead);
        const double crawl=ramp(.438,.503,u)*(1.-ramp(.719,.855,u));
        const Step fore=Step::crawl(distance,near?.509:.088,stride);
        const double across=side*(.049*reachOut+.046*peek);
        const double stretch=.193*peek+.341*reachOut;
        const double padY=mix(-reach*stretch,fore.back/spanFor(1.)-.071*chestDown,crawl);
        const double high=reach*(.029*peek+.196*reachOut+.106*crawl*fore.high);
        p.shiftPaw(i,{across,padY,high});
        p.legs[i].toe.x+=-19.*reachOut+9.*fore.pitch*crawl;
        p.legs[i].toe.z-=side*5.*reachOut;
        p.legs[i].bend.y+=.046*reachOut;
        const int j=i+2;
        const Step back=Step::crawl(distance,near?.173:.657,stride);
        const double step=ramp(.438,.556,u)*(1.-ramp(.727,.871,u));
        const double kick=(spring?.237:.172)*reach;
        p.shiftPaw(j,{side*.022*step*back.high,-.16*rearDown+step*back.back/spanFor(1.),kick*step*back.high});
        p.legs[j].toe.x+=16.*step*back.pitch;
    }
    curl(p,m,u,sign,false);
    return p;
}

inline Pose sample(const SCModel &m,const SCRoamFrame &f) {
    const bool in=f.move==SCRoamDive;
    const double u=std::isfinite(f.elapsed)?std::clamp(f.elapsed/(in?2.55:2.15),0.,1.):0.;
    const double sign=f.direction<0?-1.:1.;
    return in?enter(m,f,u,sign):emerge(m,f,u,sign);
}
} // namespace shadow::wallpaper
