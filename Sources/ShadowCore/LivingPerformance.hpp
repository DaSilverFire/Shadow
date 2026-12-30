#pragma once
// Living.h owns the floor, camera direction, contacts between pets and prop
// timing. This pass moves only the skeleton inside the supplied footprint.
#include "Living.h"
#include "LivingMotion.h"
#include "Expressions.hpp"
#include "RoamMotion.hpp"
#include "TrailActing.hpp"
#include <cstring>

namespace shadow {
namespace living_pose {

inline double arc(double t, double a, double b, double c) {
    return ramp(a,b,t)*(1.-ramp(b,c,t));
}
inline double hold(double t,double a,double b,double c,double d) {
    return ramp(a,b,t)*(1.-ramp(c,d,t));
}
inline double cycle(double x) { return x-std::floor(x); }

// A tiny animal moves more often through a smaller arc. Ears are still
// solved against the model's measured hinge, including lop and folded ears.
struct Character {
    double reach, cadence, plume, bounce;
    static Character of(const SCModel &m,int nature) {
        static constexpr Character kinds[] = {
            {1.00,1.00,.78,1.00}, // cat
            {1.02,1.04,1.30,1.06}, // dog
            { .97,1.12,.92,1.13}, // fox
            { .87,1.14,.50,1.34}, // rabbit
            { .90, .87,.71, .85}, // red panda
            {1.05,1.08,.89, .98}, // raccoon
            {1.04,1.10,.75,1.00}, // otter
            { .99,1.21,1.09,1.21}, // ferret
            { .85,1.32,.64,1.31}, // squirrel
            { .88, .94,.56, .92}, // skunk
            { .72,1.48,.34,1.08}, // hamster
            { .74,1.37,.31,1.02}, // guinea pig
            {1.04, .89,.95, .94}, // wolf
            { .93, .78,.50, .74}, // bear
        };
        static_assert(sizeof(kinds)/sizeof(*kinds)==SCSpeciesCount,"cover each movement family");
        Character v=kinds[m.species];
        switch (nature) {
        case SCLiveShy: v.reach*=.85; v.plume*=.71; break;
        case SCLiveEnergetic: v.cadence*=1.12; v.bounce*=1.12; break;
        case SCLiveChaotic: v.cadence*=1.18; v.plume*=1.19; break;
        case SCLiveAffectionate: v.plume*=1.14; break;
        case SCLiveLazy: v.cadence*=.83; v.bounce*=.79; break;
        case SCLiveCurious: v.reach*=1.05; break;
        default: break;
        }
        return v;
    }
};

struct Act {
    Pose &p;
    Expression &e;
    const SCModel &model;
    Character c;
    double t, clock, side;
    bool lead;
    unsigned lifted = 0;

    void blink(double close) {
        for (auto &eye:p.blink) eye=std::max(eye,close);
    }
    void look(double x,double z) {
        p.gaze.x=std::clamp(x,-1.,1.);
        p.gaze.y=std::clamp(z,-1.,1.);
    }
    // Aim a single pad, retaining a crease at the elbow as it folds.
    void hand(int i, V3 by, double pitch=0, double roll=0) {
        if (length(by)<1.e-6) return;
        lifted|=1u<<i;
        const double s=i ? -1. : 1.;
        p.shiftPaw(i,by*c.reach);
        const double fold=ramp(.05,.5,by.z)*c.reach;
        p.legs[i].bend=p.legs[i].bend+V3{.061*s*fold,.078*fold,-.071*fold};
        p.legs[i].toe.x+=pitch;
        p.legs[i].toe.y+=roll;
    }
    void ears(double both,double swivel) {
        for (int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            p.ears[i].x+=both*(1.-.24*model.earFold);
            p.ears[i].z+=swivel*(swivel*s>0 ? 1. : .58);
        }
    }
    void tail(double lift,double wag,double trail) {
        RoamMotion::waveTail(p,lift*c.plume,wag*c.plume,trail*c.plume);
    }
    void sink(double amount) {
        p.shiftHip({0,0,-amount*.61});
        p.shiftChest({0,0,-amount});
        p.head.z-=1.05*amount;
        p.squeeze+=.23*amount;
    }
    void happy(double degree) {
        e.joy=std::max(e.joy,degree);
        e.shine=std::max(e.shine,.81*degree);
        e.pupil=std::max(e.pupil,.66*degree);
    }
    void delight() {
        // A cheek rub rolls under the hand, then the raised paw reaches
        // after it. The second nuzzle is smaller and ends with a slow blink.
        const double lean=hold(t,.01,.24,.72,1.);
        const double rub=arc(t,.08,.34,.61)+.69*arc(t,.50,.70,.93);
        const double turn=arc(t,0,.21,.54)-.65*arc(t,.47,.69,.96);
        const double ask=arc(t,.37,.58,.86);
        p.shiftChest({.061*side*lean,-.038*rub,.041*rub});
        p.head=p.head+V3{.155*side*lean,-.083*rub,.084*rub};
        p.face=p.face+V3{-11.*rub,17.*side*turn,12.*side*lean};
        hand(side>0?0:1,{.033*side*ask,-.207*ask,.285*ask},-19.*ask);
        blink(.99*hold(t,.13,.27,.69,.91));
        happy(lean);
        ears(6.*lean,8.*side*turn);
        tail(5.*lean,15.*std::sin(t*tau*2)*lean,9.*turn);
    }
    // In the air the actor's anchor *is* its height. The pads drop with a
    // little delay while held, hang back on ascent, then spread for impact.
    void airborne(const SCLivingActor &f,double trail,double rise) {
        const bool held=f.event==SCLiveLift;
        const bool dropped=f.event==SCLiveFall;
        const bool toss=f.event==SCLiveToss;
        const double up=held?ramp(0,.36,t):hold(t,.01,.16,.68,.96);
        const double loose=held?up:(toss||dropped?1.-ramp(.05,.41,t):0.);
        const double lift=held?0.:arc(t,.01,.28,.63);
        const double tuck=held?0.:arc(t,.17,.48,.76);
        // A drop can end on a moving ledge long before its nominal
        // duration. Unfold from measured downward velocity as well as time.
        const double descend=(toss||dropped)?ramp(.45,2.75,f.velocity.y/f.size):0.;
        const double brace=held?0.:std::max(arc(t,.49,.77,.975),descend);
        if (f.event==SCLiveJump) sink(.134*arc(t,0,.107,.20));
        const double bob=std::sin(clock*6.1);
        const double swing=.212*trail*up;
        const double sag=.095*loose;
        p.shiftHip({-.4*swing,.05*tuck,-sag+.066*tuck});
        p.shiftChest({.16*swing,.04*tuck,.031*loose+.051*lift});
        p.head=p.head+V3{.44*swing,-.052*brace,.066*lift+.021*bob*loose};
        p.face.x+=11.*loose-13.*lift+13.*brace-5.*rise*up;
        p.face.y-=side*6.*tuck+8.*trail*loose;
        p.face.z+=10.*trail*up;
        p.squeeze+=.023*tuck-.032*lift;
        for (int i=0;i<4;++i) {
            const double s=i%2?-1.:1., fore=i<2?1.:-1.;
            const double pendulum=std::sin(clock*5.4+1.4*i)*loose;
            const double y=(fore>0?-.39:.33)*lift+.18*fore*tuck-.235*fore*brace+.094*pendulum;
            const double drag=loose*std::sin(clock*5.4+.95*i);
            const double z=(fore>0?.19:.07)*lift+(.28+.035*fore)*tuck+.062*brace
                         +loose*(fore>0?-.085:-.103)+.031*pendulum;
            const double x=(.077*brace+.038*loose+.04*lift)*s+.045*drag;
            p.shiftPaw(i,V3{x-swing*(fore>0?.68:1.06),y,z}*c.reach);
            p.legs[i].toe.x+=32.*loose+7.*pendulum+18.*tuck-16.*lift*fore-7.*brace;
            p.legs[i].toe.y+=s*8.*brace-9.*trail*loose;
        }
        lifted=15;
        ears(-10.*lift+8.*brace,-12.*trail*up);
        tail(-14.*loose+11.*lift-11.*brace,-13.*trail*up,8.*bob*loose);
        look(.55*trail,-.61*loose-.91*brace+.41*lift);
        e.widen=.63*up; e.pupil=.88*up;
        if (dropped||toss) p.jaw=std::max(p.jaw,.46*up);
        blink(arc(t,.85,.93,1.));
    }
    // Three exchanges on a shared beat. The receiver's response follows
    // the striking paw, so the pair do not look like two mirrored clips.
    void wrestle() {
        const double focus=hold(t,.01,.11,.85,1.);
        const double calls[]={.28,.46,.68};
        double drive=0,back=0,load=0;
        for (int k=0;k<3;++k) {
            const double u=t-calls[k];
            if ((k==1)==!lead) {
                const int paw=(k==0)==(side>0)?0:1;
                const double strike=arc(u,-.099,0,.102);
                const double high=arc(u,-.122,-.037,.093);
                const double set=arc(u,-.152,-.082,-.012);
                load+=set;
                drive+=(paw?-1.:1.)*strike;
                hand(paw,{(paw?-1.:1.)*(.09*high-.19*strike),
                          .114*set-.736*strike,.38*high+.236*strike},-34.*high+16.*strike);
                p.legs[paw].toe.z+=(paw?22.:-22.)*strike;
            } else {
                const double duck=arc(u,-.011,.044,.147);
                back+=duck;
                blink(.95*arc(u,-.018,.024,.086));
                hand(k==0?1:0,{.036*side*duck,-.09*duck,.27*duck},-31.*duck);
            }
        }
        const double playBow=arc(t,0,.13,.245)+.83*arc(t,.74,.849,.99);
        const double lean=std::abs(drive);
        p.shiftChest({.065*drive,-.16*lean+.089*back,-.17*playBow-.087*back+.055*lean});
        p.shiftHip({-.049*drive,.072*back,.049*playBow-.08*load});
        p.bodyTwist+=12.*drive;
        const double guard=std::min(1.,lean+back+arc(t,.24,.29,.35)+arc(t,.406,.46,.54)+arc(t,.62,.68,.74));
        p.head=p.head+V3{-.082*drive,.141*back+.11*guard-.033*lean,-.168*playBow-.14*back+.061*lean};
        p.face.x+=-7.*playBow-9.*back+8.*lean;
        p.face.y+=11.*drive-13.*side*back;
        p.face.z+=11.*side*back-6.*drive;
        p.jaw=std::max(p.jaw,.42*lean+.15*playBow);
        ears(-14.*load+9.*back,9.*drive);
        tail(7.*playBow,13.*side*std::sin(3*tau*t)*focus,18.*drive);
        look(-.5*drive,-.4*focus+.63*back);
        happy(.58*focus);
    }
    void snuggle(bool grooming) {
        const double close=hold(t,.01,.245,.775,1.);
        const double nuzzle=arc(t,.12,.34,.57)+.68*arc(t,.55,.736,.902);
        const bool licking=grooming&&lead;
        double lick=0,lower=0;
        if (grooming) {
            for(double at:{.29,.468,.704}) {
                lick+=arc(t,at-.057,at,at+.086);
                lower+=arc(t,at-.105,at-.034,at+.065);
            }
        }
        const double a=c.reach*close;
        const double across=grooming?.079:.17;
        // Both use the same seated animation, which sweeps the plume to
        // local +X. Fold the left sitter's plume away from its neighbour.
        // The incoming pose blend turns the tail with the rest of the body.
        if (!grooming && side>0)
            for (auto &tip:p.tail) tip.x=-tip.x;
        p.shiftChest({across*.4*side*a,-.049*a,-.041*a});
        p.head=p.head+V3{across*side*a,(licking?-.19:-.047)*a,
                         licking?.075*lick-.079*lower:-.097*a+.043*nuzzle};
        p.face.x+=licking?10.*lower-11.*lick:-5.3*nuzzle;
        p.face.y+=side*(12.*a+6.*nuzzle);
        p.face.z+=side*((grooming?6.:11.)*a-4.*nuzzle);
        if (licking) {
            p.jaw=.07*close+.665*lick;
            e.articulation=-lick;
            blink(.84*lower);
        } else {
            blink(.99*hold(t,.18,.29,.714,.89));
            p.face.x-=3.2*lick;
            p.ears[0].x+=9.1*lick;
        }
        hand(side>0?0:1,{.082*side*a,-.12*a,.13*nuzzle},-9.*nuzzle);
        happy(.95*close);
        ears(7.*close,-5.*side*close);
        tail(-4.*a,9.*std::sin(clock*2.7)*a,-8.*side*nuzzle);
    }
    void sleep(int clip) {
        // A slow exhale and a small ear flick after the head has tucked in.
        // Keep the box silhouette compact even with a long plume.
        const double asleep=clip==SCSleep ? hold(t,.31,.40,.76,.84) : 0.;
        const double breathing=asleep*std::sin(tau*((t-.31)*3.72+(side<0?.16:0.)));
        const double flick=arc(t,.616,.639,.674)-.3*arc(t,.656,.68,.707);
        p.shiftChest({0,0,.021*breathing});
        p.head=p.head+V3{.043*side*asleep,-.017*asleep,.018*breathing};
        p.face.y+=side*6.2*asleep;
        p.ears[side>0?0:1].x+=11.*flick;
        p.squeeze+=.018*asleep-.008*breathing;
        tail(0.,2.4*breathing,7.2*flick);
        blink(asleep);
        e.joy=.54*asleep;
    }
    void bat(int event) {
        // A hook winds out to the side, then crosses the body before the
        // wrist folds back. For a shared toy the other pet lets go first.
        const bool steal=event==SCLiveSteal, receiver=steal&&!lead;
        const bool toy=event==SCLiveToy;
        const double contact=steal?.54:.47;
        const int i=side>0?0:1;
        const double focus=hold(t,.01,.18,.74,1.);
        const double aim=arc(t,.055,contact-.21,contact-.04);
        const double load=arc(t,contact-.258,contact-.122,contact-.012);
        const double hit=arc(t,contact-.114,contact,contact+.135);
        const double draw=arc(t,contact+.012,contact+.157,contact+.39);
        const double follow=arc(t,contact-.027,contact+.081,contact+.244);
        const double grab=receiver ? hold(t,.025,.19,.48,.59) : 0.;
        const double recoil=receiver ? arc(t,.53,.622,.85) : 0.;
        const double drive=receiver ? grab : hit;
        const double tip=toy?arc(t,.611,.739,.89):0.;
        const double high=receiver ? recoil : load+.4*follow;
        const double slide=receiver ? -.15*recoil : .122*follow;
        p.shiftChest({side*(.08*drive-.041*high),-.163*drive-.07*tip,.034*high-.144*drive});
        p.shiftHip({-.048*side*drive,.086*draw,-.067*aim});
        p.head=p.head+V3{.068*side*drive,(steal?-.067:-.153)*drive+.074*draw,
                         -.162*drive+.042*high-.075*aim+.108*recoil-.104*tip};
        p.bodyTwist+=side*(8.*high-11.*drive);
        p.face.y+=side*(7.*aim-9.*drive+15.*recoil);
        p.face.x+=11.*aim+7.*drive-8.*recoil;
        p.face.z+=side*(9.*load-16.*follow+8.*draw);
        hand(i,{side*(.15*high-.234*drive-slide),-(steal?.766:.838)*drive+.064*high,
                .512*high+.112*drive+.1*draw},-43.*high+14.*drive,14.*side*high);
        hand(i^1,{.072*side*tip,-.52*tip,.224*tip},-14.*tip);
        look(.69*side*(load-follow),-.76*focus+.54*recoil);
        ears(-9.*load+8.*hit,9.*side*draw);
        blink(.71*arc(t,contact-.024,contact+.014,contact+.069));
        tail(7.*load,-14.*side*drive,15.*side*draw);
        e.pupil=.88*focus;
        e.widen=.52*aim+.49*recoil;
        happy(.67*(receiver?recoil:draw));
    }
    void dizzy() {
        // Simulation supplies the spin. Counter-turn to watch the tail,
        // overshoot at the braking beat, then damp the wobble into a blink.
        const double spin=hold(t,.02,.19,.567,.71);
        const double catchIt=arc(t,.556,.697,.794);
        const double elapsed=std::max(0.,t-.67);
        const double sway=std::sin(elapsed*tau*7.2)*std::exp(-6.3*elapsed)*(1.-ramp(.91,1.,t));
        p.shiftChest({side*(.084*spin+.111*sway),0,-.092*catchIt});
        p.shiftHip({-.068*side*spin,0,-.036*catchIt});
        p.head=p.head+V3{side*(.201*spin+.173*sway),.151*spin,-.193*catchIt};
        p.face.z+=side*(49.*spin-17.*catchIt+11.*sway);
        p.face.y+=side*(-12.*spin+21.*sway);
        p.face.x+=8.*catchIt;
        p.spiral=hold(t,.649,.71,.854,.938);
        blink(arc(t,.891,.935,.981));
        tail(7.*spin,-23.*side*spin,18.*side*sway);
        ears(-11.*spin,-16.*side*sway);
        look(side*spin,.11);
    }
    void startle() {
        const double flinch=arc(t,.01,.112,.219);
        const double pop=arc(t,.12,.343,.646);
        const double catchIt=arc(t,.571,.678,.823);
        const double listen=arc(t,.655,.821,.984);
        const double jump=.086*c.bounce*pop;
        sink(.124*flinch+.102*catchIt-jump);
        p.shiftHip({.051*side*pop,.06*pop,.43*jump});
        p.head=p.head+V3{.1*side*listen,.122*pop,.074*pop};
        p.face=p.face+V3{-14.*pop,14.*side*listen,side*(13.*pop-8.*listen)};
        p.squeeze-=.028*pop;
        for (int i=0;i<4;++i) {
            const double s=i%2?-1.:1.;
            p.shiftPaw(i,V3{.075*s,i<2?-.121:.111,i<2?.28:.205}*(pop*c.bounce));
        }
        if (pop>.03) lifted=15;
        ears(18.*flinch-11.*pop,12.*side*listen);
        tail(15.*pop,9.*side*listen,15.*side*catchIt);
        blink(.91*flinch+.66*catchIt);
        look(-.61*side*listen,.62*pop);
        p.jaw=std::max(p.jaw,.45*pop);
        e.pupil=.8*pop; e.widen=pop; e.shine=.6*listen;
    }
    void scratch() {
        const double lift=hold(t,.031,.224,.776,.978);
        const double z=cycle((t-.2)*6.*c.cadence);
        const double pull=std::sin(tau*z)*lift;
        p.shiftHip({0,.028*lift,-.093*lift});
        p.shiftChest({-.051*pull,.19*lift,.144*lift});
        p.head=p.head+V3{-.048*pull,.176*lift,.108*lift};
        p.bodyTwist+=7.*pull;
        p.face.x+=8.*lift;
        p.face.y-=4.*pull;
        p.squeeze+=.019*lift;
        for(int i=0;i<2;++i) {
            const double u=cycle(z+.5*i);
            // Rise clear of the post. Catch at the top, drag down slowly,
            // release and lift again. Avoid a vertical piston motion.
            const double down=hold(u,.06,.58,.67,.99);
            const double press=hold(u,0,.092,.596,.821);
            hand(i,{(i?-.046:.046)*lift,-(.231+.267*press)*lift,
                    (1.01-.423*down)*lift},(-38.+29.*down)*lift);
        }
        ears(-7.*lift,5.*pull);
        blink(.37*lift);
        tail(-5.*lift,-7.*pull,14.*pull);
        look(.24*pull,-.66*lift);
        happy(.65*lift);
    }
    void lap() {
        // A sniff precedes the lapping. Rodents have shorter nibbling
        // strokes, with a small cheek squeeze and a pause to swallow.
        const bool nibble=model.species==SCSpeciesRabbit||model.species==SCSpeciesHamster||
                          model.species==SCSpeciesGuineaPig||model.species==SCSpeciesSquirrel;
        const double eat=hold(t,.081,.211,.737,.884);
        const double swallow=arc(t,.73,.845,.985);
        const double beat=cycle((t-.14)*6.*c.cadence);
        const double tongue=arc(beat,.05,.38,.697)*eat;
        const double dip=arc(beat,0,.253,.776)*eat;
        const double chew=arc(beat,.37,.741,1.)*eat;
        const double sniff=arc(t,.013,.077,.135)+.67*arc(t,.107,.153,.195);
        p.head.y-=(nibble?.027:.058)*dip+.017*sniff;
        p.head.z+=.093*swallow+.017*chew-.029*dip;
        p.face.x+=4.5*dip-9.*swallow+2.*sniff;
        p.face.y+=2.9*side*chew;
        p.squeeze+=.021*chew;
        p.jaw=mix(p.jaw,.08+(nibble?.27:.53)*tongue,eat);
        e.articulation=nibble?-.39*chew:-tongue;
        ears(-4.*swallow,8.*side*sniff);
        blink(.87*swallow+.19*chew);
        tail(0.,3.*side*eat,9.*swallow);
        happy(.52*swallow);
    }
    void moving(int event,bool stepping) {
        const double lively=hold(t,.01,.16,.818,.999);
        double forward=0, watch=0, tilt=0;
        if (event==SCLiveTunnel) {
            sink(.19*lively);
            p.shiftHip({0,0,-.064*lively});
            p.head.z-=.102*lively;
            p.face.x+=4.*lively;
            ears(-23.*lively,0);
            tail(-21.*lively,-4.*side*lively,7.*lively);
            blink(.32*lively);
            e.widen=.94*arc(t,.72,.86,.98);
            return;
        }
        if (event==SCLiveMimic) {
            const double first=arc(t,.008,.196,.395);
            const double second=arc(t,.35,.557,.813);
            watch=side*(first-second);
            tilt=side*(arc(t,.143,.325,.54)-arc(t,.483,.702,.944));
            if (!stepping) {
                for (int i=0;i<2;++i) {
                    const double tap=i?second:first;
                    hand(i,{.151*watch*tap,-.359*tap,.24*tap},-19.*tap);
                }
            }
            look(watch,.66*std::abs(watch));
            e.pupil=.95*lively;
        } else if (event==SCLiveZoomies) {
            forward=1.09*lively;
            watch=.42*side*lively*std::sin(tau*t*2.);
            ears(-16.*lively,6.*watch);
            p.jaw=std::max(p.jaw,.37*lively);
            happy(.88*lively);
        } else {
            // The racers line up, glance at each other and reach through
            // the finish. Chase uses a low bow and looks over one shoulder.
            const bool race=event==SCLiveCompete;
            const double glance=arc(t,.102,.248,.431)+.62*arc(t,.64,.785,.94);
            const double takeoff=arc(t,.06,.151,.31);
            const double finish=arc(t,.684,.817,.94);
            watch=side*(race?.72:1.12)*glance;
            tilt=side*.42*glance;
            forward=.49*lively+.32*finish;
            sink(.086*takeoff+.036*finish);
            if (!stepping && race) {
                for(int i=0;i<2;++i) {
                    const double down=.5+.5*std::sin(tau*6.*t+i*pi+.61*side);
                    hand(i,{0,-(.09+.241*down)*lively,.145*(1.-down)*lively},-15.*(1.-down)*lively);
                }
            }
            look(watch,-.46*takeoff);
            happy(.75*finish+.42*glance);
        }
        p.shiftChest({.056*watch,-.084*forward,-.046*forward});
        p.head=p.head+V3{.083*watch,-.15*forward,-.076*forward};
        p.face.z+=19.*watch;
        p.face.y+=14.*tilt;
        ears(-5.*forward,9.*watch);
        tail(-7.*forward,-8.*watch,13.*tilt);
    }
    void tag() {
        const double strike=lead?.37:.77, caught=lead?.77:.37;
        const double bow=arc(t,.004,.054,.121);
        const double aim=arc(t,strike-.101,strike-.043,strike+.008);
        const double tap=arc(t,strike-.05,strike,strike+.058);
        const double pop=arc(t,caught-.014,caught+.032,caught+.086);
        const double turn=lead?arc(t,.417,.493,.626):arc(t,.041,.118,.231);
        const int paw=side>0?0:1;
        sink(.079*bow+.046*aim+.052*arc(t,caught+.066,caught+.095,caught+.131));
        p.shiftChest({side*.046*tap,-.105*tap,.043*pop});
        p.head=p.head+V3{side*.037*turn,-.103*bow-.065*tap,.067*pop};
        p.face.x+=9*bow-7*pop+4*tap;
        p.face.y+=side*(11*turn-8*tap);
        p.face.z+=side*(18*turn-7*aim);
        if (tap+aim>0) hand(paw,{-side*.083*tap,-.51*tap,.274*aim+.19*tap},-20*aim+7*tap);
        look(.89*side*turn,.54*pop-.5*bow);
        ears(9*pop-10*tap,10*side*turn);
        tail(-9*bow,17*side*turn,12*tap);
        happy(.64*bow+.76*pop+.56*tap);
        e.widen=.76*pop;
    }
    // The near forepaw is visible against the gap on either side. Sync the
    // pads in the camera plane, independent of reach, shyness and ear type.
    // The partner can be a different size. Each spans half its own height.
    bool broadToes() const {
        return (model.species==SCSpeciesFerret && !std::strcmp(model.name,"Kiwi")) ||
               (model.species==SCSpeciesOtter && !std::strcmp(model.name,"Lotus"));
    }
    void highFive(double yaw) {
        const double cue=lead?0.:.048;
        const double sit=hold(t,.046+cue,.276+cue,.75,.984);
        const double ready=hold(t,.14+cue,.328,.74,.904);
        const double first=hold(t,.308,.425,.437,.548);
        const double second=hold(t,.568,.675,.687,.792);
        const double tap=first+second;
        const double recoil=arc(t,.433,.513,.597)+arc(t,.686,.763,.865);
        const double nod=arc(t,.006+cue,.098+cue,.191+cue)+.67*arc(t,.762,.84,.958);
        const int i=side>0?ForeRight:ForeLeft;
        if (sit>0) {
            const auto seated=model.at(SCSit,.19+.27*t,false);
            for (int k=0;k<Pose::channels;++k)
                p.values()[k]=mix(p.values()[k],seated.values()[k],sit);
            lifted|=12;
        }
        sink(.084*nod+.067*recoil);
        p.shiftChest({-.047*side*tap,-.265*tap,.098*ready+.043*second});
        p.shiftHip({.036*side*tap,-.046*tap,0});
        p.head=p.head+V3{.078*side*tap,.103*ready-.045*tap,.107*ready+.052*second};
        p.bodyTwist-=8.*side*tap;
        p.face=p.face+V3{10.*nod+6.*tap-9.*recoil,side*(11.*recoil-6.*second),-8.*side*ready};
        hand(i,{-.138*side*ready,-.308*ready+.106*recoil,.593*ready+.133*recoil},-42.*ready);
        hand(i^1,{.034*side*ready,-.223*ready,.316*ready+.088*tap},-18.*ready);
        if (tap>0) {
            const double cs=std::cos(yaw),sn=side*std::sin(yaw);
            const double x=.5/spanFor(1.)-.157; // projected radius of the upright pad
            const double y=(-x-.323*cs)/std::max(.92,sn);
            auto &arm=p.legs[i];
            p.shiftPaw(i,(V3{-.323*side,y,1.029+.162*second}-arm.paw)*tap);
            // Turn broad, splayed toes flat to the partner's paw without
            // moving the wrist or straightening the elbow.
            arm.toe=arm.toe+(V3{broadToes()?-88.:-80.,0.,0.}-arm.toe)*tap;
        }
        look(-.28*side*ready,-.48*first-.27*second+.52*recoil);
        blink(.81*arc(t,.442,.477,.524)+.95*arc(t,.692,.744,.825));
        ears(11.*tap-9.*recoil,side*(11.*nod-8.*ready));
        tail(8.*sit,15.*side*std::sin(2.5*tau*t)*sit,16.*side*recoil);
        happy(.58*ready+.39*recoil);
    }
    // Sliding under the jumper and backing up to pounce both keep a low
    // body. Walk the diagonal pairs through that distance without playing
    // a second full-body gait on top. The planted half tracks ground travel.
    void shuffle(double cycles,double stride,double amount) {
        if (amount<=0) return;
        lifted=15;
        for(int i=0;i<4;++i) {
            const double step=cycle(cycles+((i==ForeLeft||i==HindRight) ? .25 : .75));
            const double up=std::sin(pi*std::max(0.,2.*step-1.));
            const double back=step-.25-ramp(.5,1.,step);
            p.shiftPaw(i,V3{0.,stride*back,.126*up*up}*amount);
            p.legs[i].toe.x+=11.*up*up*amount;
        }
        p.haunchTwist+=5.*std::sin(tau*cycles)*amount;
    }
    // Each pet spends one beat as the spring and one as the hurdle. The
    // partner watches the approach, ducks under the arc and checks behind.
    void leapfrog() {
        const double fly=t-(lead?0.:.44), duck=t-(lead?.44:0.);
        const double load=arc(fly,.037,.134,.182);
        const double stretch=arc(fly,.137,.204,.292);
        const double tuck=arc(fly,.194,.281,.364);
        const double reach=arc(fly,.282,.362,.424);
        const double squash=arc(fly,.393,.428,.494);
        const double spring=arc(fly,.443,.496,.55);
        const double low=hold(duck,.064,.193,.331,.453);
        const double peek=arc(duck,.30,.424,.554);
        const double listen=arc(duck,.002,.079,.168);
        const double turn=side*(lead?1.:-1.)*peek;
        sink(.201*load+.215*low+.119*squash-.066*spring);
        p.shiftHip({-.058*turn,.083*load,-.076*low-.084*load+.119*tuck});
        p.shiftChest({.067*turn,-.131*stretch-.098*reach,.081*stretch-.041*low});
        p.back.z+=.069*tuck+.052*low;
        p.head=p.head+V3{.131*turn,-.166*stretch-.105*reach+.062*low,
                         .089*stretch-.182*low+.088*peek-.067*reach};
        p.face=p.face+V3{13.*low-14.*stretch+18.*reach-12.*peek,11.*turn,31.*turn};
        for(int i=0;i<4;++i) {
            const double s=i%2?-1.:1.;
            const bool front=i<2;
            const double y=front?-.445*stretch+.189*tuck-.337*reach:
                                   .327*stretch-.256*tuck+.106*reach;
            const double z=front?.247*stretch+.345*tuck+.053*reach:
                                  .102*stretch+.362*tuck+.188*reach;
            p.shiftPaw(i,V3{s*(.119*tuck+.089*reach),y,z}*c.reach);
            p.legs[i].toe.x+=19.*tuck+(front?-21.:16.)*stretch-9.*reach;
        }
        if (stretch+tuck+reach>0) lifted=15;
        shuffle(4.*ramp(.16,.4,duck),1.49/spanFor(4.),hold(duck,.16,.197,.363,.40));
        ears(-28.*low-13.*stretch+14.*squash,13.*turn);
        // Keep the long canine plume high until the two tails have passed.
        const double flag=model.species==SCSpeciesDog?18.*hold(fly,.285,.378,.45,.54):0.;
        tail(-26.*low+14.*stretch-9.*reach+flag,-15.*turn,11.*side*(tuck-squash));
        look(.97*turn,.86*listen+.63*stretch-.86*reach);
        blink(.93*hold(duck,.182,.241,.306,.362)+.87*squash);
        e.widen=std::max(e.widen,.71*peek+.45*listen+.64*tuck);
        happy(.84*spring+.78*peek+.56*tuck);
    }
    void ledgePeek() {
        const double lean=hold(t,.054,.301,.474,.645);
        const double over=arc(t,.159,.339,.54);
        const double scan=side*(arc(t,.123,.264,.406)-arc(t,.316,.473,.631));
        const double recoil=arc(t,.47,.606,.735);
        const double wave=hold(t,.601,.701,.855,.98);
        const double fan=wave*std::sin(tau*(t-.671)*8.6);
        const int i=side>0?ForeLeft:ForeRight;
        sink(.186*lean-.094*recoil);
        p.shiftChest({.101*scan-.061*side*wave,-.208*lean+.09*recoil,0});
        p.shiftHip({-.063*scan,.068*lean,-.107*recoil});
        p.head=p.head+V3{.193*scan-.096*side*wave,-.356*lean+.146*recoil,-.152*over+.058*wave};
        p.face=p.face+V3{23.*lean+11.*over-11.*recoil,10.*scan-12.*side*wave,21.*scan};
        // Set the pads down one after the other, then lift just one of
        // them. The wrist swings farther and later than the elbow.
        for(int k=0;k<2;++k) {
            const double u=t-(k==i?0.:.063);
            const double place=hold(u,.039,.191,.426,.591);
            const double tip=arc(u,.039,.116,.191)+arc(u,.426,.515,.591);
            hand(k,{(k?-.075:.075)*place,-.375*place,.122*tip},-12.*tip);
        }
        hand(i,{side*(.311*wave+.164*fan),-.241*wave,.805*wave+.065*fan},
             -63.*wave,side*(15.*wave+27.*fan));
        look(.92*scan,-.97*lean+.44*recoil);
        ears(12.*over-11.*recoil,-14.*scan+6.*fan);
        tail(13.*lean,-19.*scan,9.*side*fan);
        blink(.96*arc(t,.517,.555,.597));
        e.wink[i]=.94*arc(t,.724,.775,.844);
        e.widen=std::max(e.widen,.65*lean+.94*recoil);
        happy(.91*wave);
    }
    void balance() {
        const double cross=hold(t,.04,.168,.813,.926);
        const double stumble=arc(t,.466,.558,.635);
        const double catchIt=arc(t,.554,.637,.726);
        const double after=arc(t,.626,.714,.816);
        const double relieved=arc(t,.822,.902,.989);
        const double sway=side*(.36*cross*std::sin(tau*(t-.117)*3.25)
                                 +stumble-.67*catchIt+.34*after);
        const double brace=stumble+.61*catchIt;
        sink(.051*cross+.123*catchIt+.065*relieved);
        p.shiftHip({-.104*sway,0,0});
        p.shiftChest({.144*sway,0,-.043*brace});
        p.head=p.head+V3{.229*sway,.055*brace,.079*stumble-.049*catchIt};
        p.bodyTwist+=16.*sway;
        p.haunchTwist-=9.*sway;
        p.face=p.face+V3{11.*cross-13.*stumble,-21.*sway,12.*sway};
        // A wide recovery step is followed by a smaller opposite one.
        const int i=side>0?ForeLeft:ForeRight;
        hand(i,{.342*side*stumble,-.181*stumble,.358*stumble},-21.*stumble,17.*side*stumble);
        hand(i^1,{-.231*side*catchIt,-.085*catchIt,.21*catchIt},-13.*catchIt);
        look(-.87*sway,-.74*cross+.93*stumble);
        ears(-7.*cross+21.*stumble,12.*sway);
        tail(12.*cross,-34.*sway,16.*side*(catchIt-stumble));
        e.widen=std::max(e.widen,.95*stumble);
        e.pupil=std::max(e.pupil,.88*brace);
        blink(.72*arc(t,.603,.634,.681)+.96*relieved);
        happy(.94*relieved);
    }
    void pounce() {
        const double stalk=hold(t,.012,.132,.295,.363);
        const double wiggle=side*hold(t,.074,.131,.256,.333)*std::sin(tau*(t-.102)*10.);
        const double wind=arc(t,.16,.301,.37);
        const double spring=arc(t,.308,.399,.508);
        const double sail=hold(t,.352,.438,.508,.601);
        const double land=arc(t,.539,.629,.819);
        const double catchIt=arc(t,.576,.69,.868);
        const double check=arc(t,.721,.847,.991);
        sink(.197*stalk+.075*wind+.172*land);
        p.shiftHip({.141*wiggle,.129*wind,.161*stalk-.174*wind+.134*sail-.082*catchIt});
        p.shiftChest({-.035*wiggle,-.156*spring-.187*catchIt,.103*spring-.076*land});
        p.back.z+=.052*wind-.067*spring;
        p.head=p.head+V3{-.037*wiggle+.115*side*check,-.139*stalk-.156*spring-.224*catchIt,
                         -.074*stalk+.106*spring-.119*catchIt+.112*check};
        p.face=p.face+V3{-8.*stalk-13.*spring+18.*catchIt,13.*side*check,16.*side*check};
        p.haunchTwist+=13.*wiggle;
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double snatch=arc(t,.516,.691+.024*s*side,.874+.036*s*side);
            hand(i,{s*(.159*sail-.119*snatch),-.357*spring-.478*sail-.641*snatch,
                    .314*spring+.217*sail+.081*snatch},-31.*spring-17.*sail+6.*snatch);
            p.shiftPaw(i+2,V3{.103*s*sail,.378*spring+.14*sail-.118*land,
                        .156*spring+.309*sail+.05*std::max(0.,s*wiggle)}*c.reach);
            p.legs[i+2].toe.x+=18.*spring+12.*sail;
        }
        if (spring+sail>0) lifted=15;
        shuffle(1.25*ramp(.03,.30,t),-.42/spanFor(1.25),hold(t,.03,.096,.241,.3));
        look(.91*side*check,-.45*wind-.92*catchIt+.42*spring);
        ears(-12.*stalk-14.*spring+17.*land,9.*wiggle+14.*side*check);
        tail(14.*stalk-16.*sail+7.*catchIt,-23.*wiggle,14.*side*check);
        blink(.85*arc(t,.585,.621,.676));
        e.pupil=std::max(e.pupil,.97*stalk+.85*check);
        e.widen=std::max(e.widen,.64*wind+.73*check);
        happy(.75*catchIt);
    }
    void orbit() {
        const double chase=hold(t,.018,.132,.762,.907);
        const double brake=hold(t,.789,.861,.892,.964);
        const double flick=arc(t,.874,.926,.992);
        const double leap=arc(t,.22,.27,.32)+arc(t,.60,.65,.70);
        const double load=arc(t,.168,.214,.245)+arc(t,.548,.594,.625);
        const double land=arc(t,.309,.335,.39)+arc(t,.689,.715,.77);
        const double bank=side*(chase-.54*leap-.79*brake+.45*flick);
        sink(.113*load+.094*land+.126*brake);
        p.shiftChest({.103*bank,-.08*chase+.113*brake,.052*leap});
        p.shiftHip({-.041*bank+.183*side*brake,0,.093*leap-.101*brake});
        p.head=p.head+V3{.154*bank,-.108*chase+.123*brake,.051*leap+.068*flick};
        p.bodyTwist+=9.*bank;
        p.face=p.face+V3{7.*chase-11.*leap-12.*brake,9.*bank,side*(24.*chase+33.*brake-9.*flick)};
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            hand(i,{.081*s*brake,-.247*leap-.365*brake,.193*leap+.053*brake},-16.*leap-12.*brake);
            p.shiftPaw(i+2,V3{.093*s*leap,.143*leap,.187*leap}*c.reach);
        }
        if (leap>0) lifted=15;
        look(.95*side*chase,-.64*chase+.62*leap);
        ears(-15.*chase+11.*brake,-11.*bank);
        tail(9.*leap-13.*brake,-21.*bank,16.*side*(flick-land));
        blink(.78*arc(t,.854,.881,.918));
        happy(.81*chase+.83*flick);
    }
    // Facing a pane. Work backwards from a projected pad height and a
    // horizontal contact plane, so the two hands meet the same edge even
    // when one shoulder is closer to the camera.
    void wallPad(int i,double yaw,double reach,double height,double amount,double pitch) {
        if (amount<=0) return;
        const double s=i%2?-1.:1., cs=std::cos(yaw), sn=std::sin(yaw);
        const double x=s*(i<2?.337:.289);
        const double y=(side*x*cs-reach/spanFor(1.))/std::max(.90,side*sn);
        const double z=(height/spanFor(1.)-(x*sn+y*cs)*depth)/upright;
        auto &leg=p.legs[i];
        p.shiftPaw(i,(V3{x,y,std::max(.169,z)}-leg.paw)*amount);
        leg.toe.x=mix(leg.toe.x,pitch,amount);
        leg.bend.x+=.092*s*amount;
        leg.bend.z-=(i<2?.109:.037)*amount;
        lifted|=1u<<i;
    }
    void wall(double yaw,bool slide,V3 muzzle) {
        // Four hand-over-hand pulls. On descent the paws stay splayed
        // against the glass, with two little checks before the drop.
        const double position=std::clamp((t-.16)/.15,0.,4.);
        const int stroke=std::min(3,int(position));
        const double pull=ramp(0.,1.,position-stroke);
        const double push=slide?0.:std::sin(pi*pull);
        const double brake=slide?arc(t,.33,.405,.479)+arc(t,.531,.612,.691):0.;
        const double crest=slide?0.:arc(t,.71,.835,.927);
        const double dip=slide?arc(t,.021,.109,.199):arc(t,.005,.065,.137);
        const double land=slide?arc(t,.734,.804,.881):arc(t,.887,.94,.99);
        const double recover=slide?arc(t,.819,.918,.996):0.;
        const double grip=slide?hold(t,.103,.248,.733,.816):hold(t,.024,.16,.758,.854);
        const double hang=slide?hold(t,.128,.25,.705,.792):hold(t,.063,.179,.739,.899);
        const double sway=slide?side*std::sin((t-.25)*tau*2.65)*hang:
                           side*(stroke%2?1.:-1.)*push;
        const double strain=slide?brake:push;
        const double low=slide?.104*(1.-brake):.039*push;
        sink(.142*dip+.175*land);
        p.shiftHip((V3{-.089*sway,-.151,.664-low}-p.hip)*hang);
        p.shiftChest((V3{.057*sway,-.383,1.189-low+.062*strain}-p.chest)*hang);
        p.back.y+=.073*hang;
        p.bodyTwist+=7.*sway;
        // Give longer snouts extra room when the animal looks down.
        const double space=std::clamp(-muzzle.y-.73,0.,.41);
        const double nod=slide?11.-18.*brake:-22.+6.*strain;
        p.head=p.head+(V3{.091*sway,-.296+.64*space,1.796-low+.053*strain}-p.head)*hang;
        p.head=p.head+V3{.068*side*recover,-.165*crest,.074*recover-.051*land};
        p.face=p.face+V3{nod*hang+9.*crest+8.*land-11.*recover,
                         -9.*sway+13.*side*recover,-side*(14.*hang+7.*brake)};
        if (slide) {
            // Find the landing spot before letting go. Turning into the
            // room keeps a long muzzle clear as the hind feet swing down.
            const double out=hold(t,.648,.765,.817,.956);
            p.face.z=mix(p.face.z,-.91*yaw*degrees,out);
            const double back=hold(t,.676,.758,.793,.888);
            const double reach=std::clamp(-model.standing.head.y-.775,0.,.26);
            p.head=p.head+V3{-.102*side*out,(.312+.85*reach)*back,0.};
            p.shiftChest({0.,(.093+.42*reach)*back,0.});
        }
        for (int i=0;i<2;++i) {
            const bool nearPaw=(i==ForeRight)==(side>0);
            const bool locked=nearPaw==(stroke%2==0);
            const double hook=slide?0.:ramp(.61,.76,t);
            const double open=locked?0.:push;
            const double high=mix(locked?1.-pull:pull,1.,hook);
            const double h=slide?.425+.045*brake+.024*sway*(nearPaw?1.:-1.):.242+.208*high;
            const double spread=(broadToes()?.139:.117)*open;
            const double handGrip=slide?grip:hold(t,nearPaw?.024:.064,.16,.758,nearPaw?.852:.829);
            wallPad(i,yaw,(broadToes()?.361:.367)-spread,h,handGrip,-80.+22.*open);
            // Opposite hind foot drives each pull, then trails over the lip.
            const double heel=slide?.073+.052*brake:.073+.114*(1.-high);
            const double footGrip=slide?hang:hold(t,.091,.202,.75,nearPaw?.892:.864);
            wallPad(i+2,yaw,.368-(locked?.106*push:0.),heel,footGrip,-78.);
            if (crest>0) {
                const double reach=crest*(1.-handGrip);
                hand(i,{0.,-.42*reach,.293*reach},-12.*reach);
                p.shiftPaw(i+2,V3{0.,.156,.217}*(crest*(1.-footGrip)));
            }
        }
        ears(-13.*hang+17.*brake+9.*land,-8.*sway+9.*side*recover);
        tail(-21.*hang+11.*crest,15.*sway,12.*side*(brake-land));
        look(-.4*sway,slide?-.86*hang+.49*brake:.94*hang-.74*crest);
        blink(.56*brake+.91*land);
        e.widen=std::max(e.widen,.62*hang+.33*strain);
        happy(.64*crest+.93*recover);
    }
    void duet() {
        const double music=hold(t,.013,.138,.842,.982);
        const double invite=arc(t,lead?.007:.051,lead?.076:.122,.187);
        const double bow=arc(t,.865,.93,.997);
        double hop=0.,plant=0.,swing=0.,wave=0.;
        for(int k=0;k<4;++k) {
            const double u=t-(.22+.2*k);
            const double up=arc(u,-.075,0.,.068);
            const double down=arc(u,-.123,-.08,-.032)+arc(u,.047,.085,.132);
            const double s=k%2?-side:side;
            const int i=s>0?ForeLeft:ForeRight;
            const double fan=arc(u,-.079,.017,.117);
            hop+=up;
            plant+=down;
            swing+=s*up;
            wave+=s*fan;
            hand(i,{.319*s*fan,-.184*up,(k==3?.816:.633)*fan},-51.*fan,21.*s*fan);
            hand(i^1,{-.088*s*up,-.229*up,.22*up},-14.*up);
            p.shiftPaw(3-i,V3{-.178*s,.121,.268}*(up*c.reach));
            p.shiftPaw(i+2,V3{.069*s,-.211,.103}*(up*c.reach));
            p.legs[3-i].toe.x+=19.*up;
        }
        if (hop>0) lifted=15;
        sink(.064*plant+.138*bow-.057*c.bounce*hop);
        p.shiftHip({-.081*swing,0,-.047*plant});
        p.shiftChest({.093*swing,-.067*bow,.036*hop});
        p.head=p.head+V3{.157*wave,-.098*bow,.073*invite+.042*hop};
        p.face=p.face+V3{-9.*hop+18.*bow,-17.*wave+12.*side*invite,17.*side*invite+13.*swing};
        p.bodyTwist+=12.*swing;
        ears(-8.*hop+12.*plant,12.*wave);
        tail(9.*hop,-24.*swing,15.*wave);
        look(.84*side*invite+.61*wave,.51*hop-.66*bow);
        blink(.85*arc(t,.273,.303,.365)+.95*bow);
        happy(.94*music);
    }
    void boop(double yaw,V3 muzzle) {
        const double delay=lead?0.:.064;
        const double ask=arc(t,.013+delay,.139+delay,.285+delay);
        const double sniff=arc(t,.052+delay,.091+delay,.148+delay)+arc(t,.15+delay,.2+delay,.274+delay);
        const double meet=hold(t,.164+.15*delay,.448,.472,.647);
        const double surprise=arc(t,.464,.59,.754);
        const double settle=arc(t,.568,.706,.831);
        const double nod=arc(t,.719,.827,.976);
        const double eager=hold(t,.03,.264,.812,.994);
        sink(.059*ask-.079*surprise+.089*settle+.054*nod);
        p.head=p.head+V3{.052*side*ask,-.071*sniff+.117*surprise,.069*surprise};
        p.face=p.face+V3{6.*sniff-14.*surprise+11.*nod,14.*side*(ask-surprise),-9.*side*ask};
        // At contact face directly along the screen. The mesh's foremost
        // muzzle point then projects to the same plane on both sides.
        if (meet>0) {
            const double aim=(.505/spanFor(1.)+muzzle.y)/std::max(.92,side*std::sin(yaw));
            // At a quarter turn the lateral offset of the foremost vertex
            // projects vertically. Broad noses can touch off the midline.
            const double toward=side*muzzle.x-aim*std::cos(yaw);
            const double height=(.34/spanFor(1.)-toward*depth)/upright-muzzle.z;
            const V3 delta=(V3{0.,-aim,height}-p.head)*meet;
            p.shiftChest(delta*.54);
            p.shiftHip(delta*.148);
            p.head=p.head+delta;
            p.face=p.face+(V3{0.,0.,side*90.-yaw*degrees}-p.face)*meet;
            p.squeeze*=1.-meet;
            p.jaw*=1.-meet;
        }
        hand(side>0?ForeRight:ForeLeft,{-.058*side*surprise,-.127*surprise,.291*surprise},-18.*surprise);
        ears(-8.*ask+18.*surprise,11.*side*nod);
        tail(7.*surprise,12.*side*std::sin(3.*tau*t)*eager,16.*side*nod);
        look(.62*side*ask,-.31*meet+.49*surprise);
        blink(hold(t,.47,.516,.568,.65)+.62*nod);
        e.widen=std::max(e.widen,.91*surprise);
        happy(.52*meet+.89*settle+.78*nod);
    }
    void play(const SCLivingActor &f,double lag,double rise,bool stepping,V3 muzzle) {
        const auto restingGaze=p.gaze;
        switch (f.event) {
        case SCLivePet: delight(); break;
        case SCLiveTag: tag(); break;
        case SCLiveHighFive: highFive(f.yaw); break;
        case SCLiveLeapfrog: leapfrog(); break;
        case SCLiveLedgePeek: ledgePeek(); break;
        case SCLiveBalance: balance(); break;
        case SCLivePounce: pounce(); break;
        case SCLiveOrbit: orbit(); break;
        case SCLiveClimb: case SCLiveSlide: wall(f.yaw,f.event==SCLiveSlide,muzzle); break;
        case SCLiveDuet: duet(); break;
        case SCLiveBoop: boop(f.yaw,muzzle); break;
        case SCLiveJump: case SCLiveFall: case SCLiveLift: case SCLiveToss: airborne(f,lag,rise); break;
        case SCLiveWrestle: wrestle(); break;
        case SCLiveCuddle: case SCLiveGroom: snuggle(f.event==SCLiveGroom); break;
        case SCLiveSteal: case SCLiveKnock: case SCLiveToy: bat(f.event); break;
        case SCLiveSleepTogether: case SCLiveBed: case SCLiveBoxNap: sleep(f.clip); break;
        case SCLiveDizzy: dizzy(); break;
        case SCLiveStartle: startle(); break;
        case SCLiveEat: lap(); break;
        case SCLiveScratch: scratch(); break;
        case SCLiveMimic: case SCLiveZoomies: case SCLiveChase: case SCLiveCompete: case SCLiveTunnel:
            moving(f.event,stepping); break;
        default: break;
        }
        if (f.event>=SCLiveHighFive && f.event<=SCLiveBoop)
            p.gaze=restingGaze+(p.gaze-restingGaze)*hold(t,0.,.058,.942,1.);
    }
};

// Per-actor state. Only one of these lives on the companion, irrespective
// of the number of props, displays or other pets in the scene.
struct Performance {
    SCLivingActor previous{};
    bool active=false;
    // Measured once per active actor. A model switch clears active and
    // resets this value along with the stance, springs and previous frame.
    V3 muzzle{};
    static V3 nose(const SCModel &m) {
        const V3 base=m.rig.rest[m.rig.head].at;
        V3 tip{0.,-.5,-.14};
        for (int i=0;i<m.mesh.vertexCount;++i) {
            const auto &v=m.mesh.vertices[i];
            if (v.bones[0]!=m.rig.head || v.weights[0]<128) continue;
            const V3 d=V3{v.position[0],v.position[1],v.position[2]}-base;
            if (d.y<tip.y && d.y> -1.25 && std::abs(d.x)<.22 && std::abs(d.z)<.32) tip=d;
        }
        return tip;
    }
    Feet paws;
    EarFollow ears;
    Stride stride;
    BrushSpring brush;
    double turn=0, rise=0, lag=0, phaseOffset=0, age=0;
    double landing=1, impact=0;
    static bool airborne(const SCLivingActor &f) {
        return f.move==SCLiveAir||f.move==SCLiveHeld;
    }
    static bool sleep(const SCLivingActor &f) {
        return f.event==SCLiveBed||f.event==SCLiveBoxNap||f.event==SCLiveSleepTogether;
    }
    static bool moving(const SCLivingActor &f) {
        return f.clip==SCWalk||f.clip==SCRun||f.clip==SCTrot;
    }
    static int guide(const SCLivingActor &f) {
        // A grooming pet reaches another cheek, not its own foot. Use a
        // quiet support pose. Likewise a paw swat has its own contact beat.
        switch (f.event) {
        case SCLiveScratch: case SCLiveKnock: case SCLiveLift: case SCLiveToss:
        case SCLiveFall: case SCLiveJump: case SCLivePet: return SCIdle;
        case SCLiveGroom: return f.lead?SCIdle:SCSit;
        case SCLiveDizzy: return f.eventPhase<.69?SCRun:SCIdle;
        default:return f.clip;
        }
    }
    bool same(const SCLivingActor &f,double dt) const {
        return active&&dt==0&&previous.anchor.x==f.anchor.x&&previous.anchor.y==f.anchor.y&&
            previous.clip==f.clip&&previous.phase==f.phase&&previous.side==f.side&&previous.size==f.size&&
            previous.event==f.event&&previous.lead==f.lead&&previous.eventPhase==f.eventPhase&&previous.yaw==f.yaw&&
            previous.move==f.move&&previous.personality==f.personality&&previous.lift==f.lift;
    }
    void sample(Pose &p,Expression &face,Easing &blend,const SCModel &m,const SCLivingActor &f,double dt) {
        const bool fresh=!active;
        if (fresh) {
            *this={};
            active=true;
            previous=f;
        }
        const bool changed=f.lead!=previous.lead || f.event!=previous.event || f.eventPhase+.03<previous.eventPhase ||
                           (f.side<0)!=(previous.side<0);
        const bool stepping=moving(f), running=f.clip==SCRun;
        const bool flight=airborne(f);
        const bool landed=!flight&&airborne(previous);
        if (landed) {
            landing=0;
            impact=.066+.053*std::abs(rise);
        }
        const bool swap=changed||f.clip!=previous.clip;
        if (swap) {
            const double ease=landed?.106:flight?.109:sleep(previous)||sleep(f)?.255:
                              f.event==SCLiveStartle?.087:RoamMotion::bridge(previous.clip,f.clip);
            if (ease>0) blend.begin(ease);
        }
        if (changed) age=0;
        age+=dt;
        landing+=dt;

        const auto c=Character::of(m,f.personality);
        const Vec shift=floorOf(f.anchor)-floorOf(previous.anchor);
        const double unit=f.size/standardSize;
        if (f.size!=previous.size||length(shift)>f.size*1.2||landed) paws.reset();
        else if (!stepping&&!flight) paws.carry(shift);
        if (dt>0) {
            const double speed=1./(dt*f.size);
            lag+=(std::tanh(shift.x*speed*.42)-lag)*closing(dt,.096);
            rise+=(std::tanh((previous.anchor.y-f.anchor.y)*speed*.37)-rise)*closing(dt,.045);
            turn+=(std::clamp(wrap(f.yaw-previous.yaw)/dt,-9.,9.)-turn)*closing(dt,.052);
        }

        Feet::Stance stance{};
        stance.size=f.size;
        stance.root=floorOf(f.anchor);
        stance.yaw=f.yaw;
        stance.turning=turn;
        stance.velocity=stepping ? floorOf(f.velocity) : Vec{};
        stance.effort=std::min(660.,length(stance.velocity)/unit);
        stance.still=!stepping;
        stance.running=running;
        stance.hurry=ramp(455.,600.,stance.effort);
        stance.grounded=!flight&&!sleep(f)&&f.event!=SCLiveDizzy&&f.event!=SCLiveStartle;
        if (stepping&&(!moving(previous)||previous.clip!=f.clip)) {
            double best=1.e30;
            for(int k=0;k<16;++k) {
                const auto cost=paws.fit(m.at(f.clip,k/16.),stance);
                if (cost<best) { phaseOffset=k/16.-f.phase; best=cost; }
            }
        }

        const int support=guide(f);
        // Unrelated antics in an idle clip would fight the gesture. Keep
        // its breathing but ease the gaze toward a quiet reference pose.
        const double phase=support==f.clip?f.phase:cycle(age/std::max(.01,m.clips[support].seconds));
        if (stepping && f.event!=SCLiveDizzy) {
            const double foot=cycle(f.phase+phaseOffset);
            stride.move(running,std::max(73.,stance.effort),dt);
            p=m.edits&&!m.edits->frames[f.clip].empty()?m.at(f.clip,foot):stride.sample(m,running,foot);
        } else {
            // A hand-authored jump on the idle slot must not be replayed
            // inside a carry, already moving in world space.
            const bool authored=support==f.clip && !flight;
            p=m.at(support,phase,authored);
            const bool edited=authored && m.edits && !m.edits->frames[support].empty();
            if (f.event!=SCLiveNone && (support==SCIdle||support==SCSit) && !edited) {
                p.face=p.face*.23;
                p.gaze=p.gaze*.18;
                if (m.species==SCSpeciesDog) p.jaw*=.43;
            }
        }
        auto mood=Expression::take(p,m.dog,support,phase);
        Act act{p,mood,m,c,f.eventPhase,age*c.cadence,f.side<0?-1.:1.,f.lead!=0};
        if (stepping&&f.event!=SCLiveDizzy) {
            const double bank=std::tanh(.187*turn);
            p.shiftChest({.061*bank,0,-.041*std::abs(bank)});
            p.shiftHip({-.032*bank,0,0});
            p.face.y-=5.2*bank;
            p.face.z+=13.2*bank;
            p.bodyTwist+=4.4*bank;
            act.tail(0,-6.9*bank,-9.5*bank);
        }
        if (muzzle.y==0 && (f.event==SCLiveBoop||f.event==SCLiveClimb||f.event==SCLiveSlide))
            muzzle=nose(m);
        act.play(f,lag,rise,stepping,muzzle);
        const double wag=stepping?.89:(f.event==SCLivePet||f.event==SCLiveToy||f.event==SCLiveWrestle)?.66:0.;
        brush.apply(p,m,dt,sleep(f)?0.:std::tanh(turn*.17),flight?-rise:0.,wag);
        if (fresh) face=mood;
        else face.follow(mood,closing(dt,.027));
        face.perform(p,m);
        blend.apply(p,dt);
        if (landing<.29 && !flight) {
            const double catchIt=arc(landing,0,.073,.176);
            act.sink(impact*(catchIt-.36*arc(landing,.118,.194,.29)));
            act.blink(.65*catchIt);
            act.ears(14.*catchIt,0);
        }
        ears.apply(p,m,dt,turn,p.gaze.x,sleep(f));
        stance.lifted=act.lifted;
        if (support==SCSit) stance.lifted|=12;
        paws.place(p,dt,stance);
        if (!flight||f.lift<.04*f.size) Feet::keepAbove(p);
        previous=f;
    }
};

} // namespace living_pose
} // namespace shadow
