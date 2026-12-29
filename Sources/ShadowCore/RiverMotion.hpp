#pragma once
// Otters transfer their weight in a low, rolling stride. Ferrets collect
// the back first and let it uncoil from shoulders to hips. The four contact
// times still come from the shared walk, including on a custom movement rig.
#include "ForestMotion.hpp"

namespace shadow::river {
using detail::eased;
using forest::shut;
using forest::wave;
using forest::wrist;
using sprint_detail::arc;
using sprint_detail::beat;
using sprint_detail::mix;

inline bool active(const SCModel &m) {
    return m.species == SCSpeciesOtter || m.species == SCSpeciesFerret;
}

inline void travel(Pose &p, bool otter, int c, double t) {
    const bool dash = c == SCRun || c == SCCanter;
    const double effort = dash ? 1 : c == SCTiptoe ? .29 : c == SCWalk ? .57 : .77;
    const double front = wave(t+.084), rear = wave(t-.118), land = wave(2*t-.206);
    const double collect = wave(t-.21)*effort;
    if (otter) {
        p.shiftHip({-.075*rear, .019, -.063+.022*land});
        p.shiftChest({.057*front,-.029,-.075+.021*wave(2*t-.34)});
        p.bodyTwist += 8*front;
        p.haunchTwist -= 7*rear;
        p.back.z += .045-.039*collect;
        p.head = p.head+V3{.059*front,-.063,-.092+.032*wave(2*t-.42)};
        p.face = {2.8*land-3., 6.*front, -8.*rear};
    } else {
        p.shiftHip({-.04*rear, .037-.078*collect,-.087+.055*wave(t-.078)});
        p.shiftChest({.043*front,-.042+.048*collect,-.117-.042*wave(t-.222)});
        p.back.z += .101+.124*collect;
        p.bodyTwist += 4.*front;
        p.head = p.head+V3{.079*front,-.082,-.143-.051*wave(t-.33)};
        p.face = {6.+4.*land, -5.*front, 9.*front};
    }
    p.gaze = {.19*front, otter ? .24 : -.39, .84};
    for (int j=0; j<4; ++j) {
        const double s = (j%2) ? -1. : 1.;
        const double free = eased(.211,.47,p.legs[j].paw.z)*effort;
        // The only correction to the original reach happens in the air.
        p.shiftPaw(j,{(otter ? .058 : -.018)*s*free,(j<2 ? -.05 : .054)*free,
                      (otter ? -.019 : .058)*free});
        p.legs[j].toe.z += s*(otter ? 14 : -7)*free;
        p.legs[j].toe.x += (otter ? 7 : 16)*free;
    }
}

inline void notice(Pose &p,bool otter,int clip,double t) {
    const double look = beat(t,.022,.218,.683,.982);
    const double a = arc(t,.112,.219,.368), b = arc(t,.46,.622,.855);
    const double sniff = arc(t,.201,.267,.329) + .63*arc(t,.319,.369,.428);
    const double lean = a-b, high = clip == SCLoading ? .67 : 1.;
    const double tip = (otter ? 1. : -1.)*high;
    p.shiftChest({.049*lean, -.027*look, tip*.046*look+.016*sniff});
    p.head = p.head+V3{.093*lean, -.057*look, .124*tip*look+.042*sniff};
    p.face = p.face+V3{tip*(-11.*look+5.*sniff), (otter ? 13. : -11.)*lean,17.*lean};
    p.gaze = mix(p.gaze, {-.22*lean, .52*tip, .72},look);
    for (int j=0; j<2; ++j) {
        const double side = j ? -1. : 1.;
        const double perk = arc(t,.193+.29*j,.251+.29*j,.341+.29*j);
        p.ears[j] = p.ears[j]+V3{12.*perk,-16.*side*perk,12.*lean};
    }
    shut(p, arc(t,.719,.765,.811));
}

inline void call(Pose &p,const SCModel &m,bool otter,double t) {
    p = m.standing;
    const double pre = arc(t,.02,.113,.216);
    const double a = otter ? arc(t,.13,.31,.50) : arc(t,.085,.176,.288);
    const double b = otter ? arc(t,.472,.611,.797) : arc(t,.302,.39,.487);
    const double c = otter ? 0. : arc(t,.515,.611,.721) + .52*arc(t,.72,.792,.867);
    const double note = a+.88*b+.83*c;
    const double side = a-b+.49*c;
    p.shiftChest({.023*side, -.04*note, .052*note-.037*pre});
    p.head = p.head+V3{.051*side, -.063*note, (otter ? .123 : .068)*note-.079*pre};
    p.face = p.face+V3{(otter ? -22. : -9.)*note+7.*pre,10.*side,7.*side};
    p.jaw = (otter ? .534 : .481)*note;
    p.ears[0].y += 14*side;
    p.ears[1].y -= 17*note;
    shut(p,.88*pre+.42*note);
}

inline void trust(Pose &p,const SCModel &m,bool otter,double t) {
    p = m.standing;
    const double u = beat(t,.012,.251,.739,.992);
    const double first = arc(t,.12,.315,.50), second = arc(t,.471,.641,.851);
    const double rub = first-second, nudge = first+second;
    if (otter) {
        // Come upright enough to cradle both paws beneath the chin.
        p.shiftHip({.025*rub,.015*u,-.124*u});
        p.shiftChest({.045*rub,.25*u,.149*u});
        p.head = p.head+V3{.113*rub,.246*u,.106*u-.082*nudge};
        p.face = p.face+V3{8.*nudge,-11.*rub,7.*rub};
        for (int j=0;j<2;++j) {
            const double s=j ? -1.:1.;
            const double hug=beat(t,.045+.029*j,.271+.02*j,.745-.017*j,.952-.024*j);
            wrist(p,j,hug,{s*.189+.048*rub,-.759+.052*nudge,.947+.054*nudge},
                   {-42.-9.*nudge,26.*s,-43.*s},.098);
        }
    } else {
        // An S-shaped lean leads the forehead across the hand twice.
        p.shiftChest({.06*rub,-.072*u,-.075*u});
        p.shiftHip({-.058*rub,.011*u,.034*u});
        p.back.z += .124*u;
        p.head = p.head+V3{.176*rub,-.151*nudge,-.113*u+.085*nudge};
        p.face = p.face+V3{-9.*nudge,-16.*rub,-14.*rub};
    }
    p.gaze = mix(p.gaze,{0,.47,.45},u);
    shut(p,std::min(1.,u*(.81+.25*nudge)));
    for (int j=0;j<2;++j) {
        p.ears[j].x -= 17.*u;
        p.ears[j].y += (j ? -12. : 12.)*nudge;
    }
    for (int j=0;j<tailJoints;++j) {
        const double a=(j+1.)/tailJoints;
        p.tail[j].x += .093*wave(t*2-.21*a)*a*u;
    }
}

inline void play(Pose &p,const SCModel &m,int c,double t) {
    const bool otter=m.species==SCSpeciesOtter;
    if (c==SCPurr) { trust(p,m,otter,t); return; }
    if (c==SCMeow) { call(p,m,otter,t); return; }
    if (c!=SCYawn && c!=SCEat) p.jaw=0;
    switch(c) {
    case SCTiptoe: case SCWalk: case SCTrot: case SCCanter: case SCRun:
        travel(p,otter,c,t);
        break;
    case SCIdle: case SCSit: case SCLoading: case SCListen:
        notice(p,otter,c,t);
        break;
    case SCLie: case SCSleep: case SCWake: case SCQuick:
    case SCDream: case SCBelly: case SCResettle:
        forest::rest(p,otter,c,t);
        break;
    case SCStalk: case SCPounce:
        forest::hunt(p,otter,c,t);
        break;
    case SCGroom:
        forest::groom(p,m,!otter,t);
        if (!otter) p.shiftHip({0,0,.044*beat(t,.01,.14,.83,.98)});
        break;
    case SCKnead:
        forest::treat(p,m,otter,t);
        if (!otter) p.shiftHip({0,0,.094*beat(t,.01,.21,.79,.99)});
        break;
    case SCTailChase:
        forest::investigate(p,m,otter,t);
        if (!otter) p.shiftHip({0,0,.067*beat(t,.01,.17,.82,.99)});
        break;
    case SCRear:
        forest::rear(p,otter,t);
        break;
    default:
        forest::accents(p,otter,c,t);
    }
    // A rudder trails low, a ferret's brush follows the arch. Fade into
    // the shared wrap during sleep, rolls and falls to keep it off the floor.
    if (otter && (c==SCCoin || c==SCTimber))
        p.offset.z+=.038*beat(t,.14,.346,.71,.951);
    if (!otter) {
        // The lowered, longer ferret folds its haunches underneath when
        // seated. Ease into the same support height at either transition.
        // Groom, knead and tail chase inherit this shift from SCSit.
        const bool seated = c==SCSit || c==SCLoading || c==SCYawn || c==SCScratch ||
                            c==SCGroove || c==SCEat || c==SCYum || c==SCType ||
                            c==SCPeek || c==SCStretch;
        const double sit = c==SCLower ? eased(.11,.92,t) : c==SCRise ? 1-eased(.08,.89,t) : seated ? 1. : 0.;
        p.shiftHip({0,0,.091*sit});
        if (c==SCLoading) p.shiftHip({0,0,.041*beat(t,.08,.201,.743,.892)});
        if (c==SCTrip || c==SCCopter) p.offset.z+=.124*beat(t,.391,.556,.812,.964);
        if (c==SCDuck) p.back.z+=.031*beat(t,.073,.171,.799,.927);
    }
    forest::brush(p,otter,c,t);
    const bool gait = c==SCRun || c==SCCanter || c==SCWalk || c==SCTiptoe || c==SCTrot;
    const bool rest = c==SCIdle || c==SCListen;
    const double trail = gait ? 1 : rest ? beat(t,.015,.211,.811,.988) : 0;
    if (trail>0.) {
        V3 end{};
        for (int i=0; i<tailJoints; ++i) {
            const double u=(i+.5)/tailJoints;
            const double q=wave(t-.31*u);
            const double angle=.28 + 1.73*u + (.30+.13*u)*q;
            const double tilt=(otter ? -.53 : -.34) + (otter ? .48 : .81)*eased(.34,.94,u)
                            + .098*wave(2*t-.36*u);
            end = end+V3{std::sin(angle)*std::cos(tilt),std::cos(angle)*std::cos(tilt),std::sin(tilt)}*.159;
            p.tail[i] = mix(p.tail[i],end,.63*trail);
        }
    }
}

inline const char *title(const SCModel &m,int c) {
    const bool otter=m.species==SCSpeciesOtter;
    switch(c) {
    case SCIdle: return otter ? "Listen upriver" : "Sniff the air";
    case SCWalk: return otter ? "Paddle steps" : "Slither walk";
    case SCRun: return otter ? "River dash" : "Slinky bound";
    case SCPurr: return otter ? "Paw cuddle" : "Forehead rub";
    case SCMeow: return otter ? "Whistle" : "Dook";
    case SCSit: return otter ? "Sit tall" : "Sit and sniff";
    case SCLoading: return otter ? "Watch upstream" : "Listen closely";
    case SCTailChase: return otter ? "Inspect a paw" : "Tail inspection";
    case SCGroom: return otter ? "Rub cheeks" : "Groom fur";
    case SCKnead: return otter ? "Catch a snack" : "Stash a treat";
    case SCSleep: return otter ? "Riverside nap" : "Nest curl";
    default: return nullptr;
    }
}
} // namespace shadow::river
