#pragma once
#include "Follow.hpp"
#include "Model.hpp"

// A contact-driven performance for the embossed side of the wallpaper.
// All coordinates are in apparent pet sizes, with y increasing downward.
// If (x,y,z) is a skinned vertex, c=cos(out.yaw), s=sin(out.yaw):
//  X = out.span*(x*c-y*s), depthPlane = x*s+y*c
//  Y = out.anchor.y-out.span*(z*cos(out.elevation)+depthPlane*sin(out.elevation))
//  Z = out.span*(z*sin(out.elevation)-depthPlane*cos(out.elevation)) toward the viewer.
namespace shadow::underwalk {

inline double bell(double t,double a,double b,double c) {
    return ramp(a,b,t)*(1.-ramp(b,c,t));
}

struct Contact {
    double reach,lift,flex,load;
};

// The gait clock comes from path length, including the two half-steps at
// the fold. Across the join it may be negative or span several revolutions.
// During stance each pad goes back by the exact distance the surface moves.
// During recovery the tangent at each end matches the same world contact.
inline Contact foot(double beat,SCSpecies family,bool fore,double side,double dir) {
    const bool small=family==SCSpeciesHamster || family==SCSpeciesGuineaPig;
    const bool bound=family==SCSpeciesRabbit;
    const bool bear=family==SCSpeciesBear;
    const double stride=small?.44:.88;
    const double duty=bound?(fore?.343:.403):small?.537:bear?.57:.528;
    const double lead=bound?.49:small?.173:bear?.118:.141;
    // Preserve the half-cycle separation as the traveller turns around.
    const double offset=bound?.029*(1.+side*dir):.25*(2.+side-dir);
    const double phase=beat*(small?2.:1.)/tau+(fore?0.:lead)+offset;
    const double t=phase-std::floor(phase);
    const double u=std::clamp((t-duty)/(1.-duty),0.,1.);
    return {stride*(.5*duty-t+ramp(0.,1.,u)),bell(u,0.,.48,1.),
            bell(u,0.,.232,.605)-.45*bell(u,.51,.76,1.),bell(t,0.,.135,duty)};
}

// In profile the original idle swish can point straight into the camera.
// Lay the spine of the tail in an arch, preserving every segment length.
// The base follows the hips and a softer wave reaches the tip later.
inline void sweep(Pose &p,const SCModel &m,double beat,double clock,double dir,double gather) {
    if (m.tailLength<3) return;
    const int last=std::min(m.tailLength,tailJoints);
    const auto tip=p.tail[last-1];
    const bool canine=m.species==SCSpeciesDog;
    const bool curled=canine && (tip.y<0. || (tip.y<.24 && tip.x<.38));
    const bool plume=m.species==SCSpeciesSkunk || m.species==SCSpeciesSquirrel;
    const double front=1.-dir*dir;
    V3 raw{},trail{};
    for(int i=0;i<tailJoints;i++) {
        const double k=std::min(1.,(i+.5)/last);
        const double wave=std::sin(beat-3.2*k-.4);
        const double swish=std::sin(clock*(canine?7.6:3.6)-2.7*k);
        const double lag=.10*wave+.088*swish;
        double pitch=0.;
        switch(m.species) {
        case SCSpeciesCat: pitch=.12+1.82*k+.33*k*k+lag;break;
        case SCSpeciesDog:
            pitch=curled?.28+3.75*k:.14+std::clamp(tip.z,.11,1.)*.73*k;
            pitch+=1.32*lag;
            break;
        case SCSpeciesSkunk:
        case SCSpeciesSquirrel: pitch=.19+2.23*k+.12*wave;break;
        case SCSpeciesRedPanda: pitch=.52-.82*k+.68*k*k+lag;break;
        case SCSpeciesFox: pitch=.03+.50*k-.58*k*k+1.43*lag;break;
        case SCSpeciesWolf: pitch=-.32+.37*k+.76*lag;break;
        case SCSpeciesOtter:
        case SCSpeciesFerret: pitch=-.27+.43*k+lag;break;
        default: pitch=-.23+.51*k+lag;break;
        }
        pitch+=.084*k*std::sin(2.*beat-3.4*k);
        // Carry a raised tip out to one side as the hips pivot. Let it
        // pass behind the head at shoulder level, clear of the two ears.
        const bool high=plume || m.species==SCSpeciesCat || curled;
        pitch*=(1.-.43*gather)*(1.-(high?.69:.24)*front);
        pitch-=front*(high?.364:.038);
        const double yaw=front*(1.15+.19*k)+(canine?.37:plume?.13:.22)*swish+.12*wave;
        const double width=std::cos(pitch);
        const V3 along{std::sin(yaw)*width,std::cos(yaw)*width,std::sin(pitch)};
        const auto segment=p.tail[i]-raw;
        raw=p.tail[i];
        trail=trail+along*length(segment);
        p.tail[i]=trail;
    }
}

inline bool sample(const SCModel &model,const SCRoamFrame &f,SCPortrait &out) {
    out={};
    const auto &r=model.rig;
    if (!(f.size>0.) || !std::isfinite(f.size+f.age+f.beat+f.direction+f.elapsed) ||
        r.count<=0 || r.count>SCBoneLimit || r.head<0 || r.chest<0) return false;
    // At the apex of a same-corner turn a sub-texel reversal can flip
    // a coverage sample. Ease the final fraction of a degree into the
    // centered pose, leaving the stride on both sides unchanged.
    const double yaw=std::clamp(f.direction,-1.,1.);
    const double dir=yaw*ramp(.00025,.004,std::abs(yaw));
    const double beat=std::remainder(f.beat,tau);
    const double clock=std::remainder(f.age,tau*10.);
    const bool small=model.species==SCSpeciesHamster || model.species==SCSpeciesGuineaPig;
    const bool spring=model.species==SCSpeciesRabbit;
    const bool heavy=model.species==SCSpeciesBear || model.species==SCSpeciesRedPanda;
    const bool low=model.species==SCSpeciesFerret || model.species==SCSpeciesOtter;
    const double phase=small?2.*beat:beat;
    const double footfall=spring?beat:2.*phase;
    const double drift=std::sin(phase+.39);
    const double weight=std::cos(footfall-.91);
    const double bounce=spring?.126:small?.028:heavy?.039:.055;
    const double hipLoad=std::cos(footfall+.68);
    const double crouch=f.move==SCRoamDive ? 1.-ramp(.67,.96,f.elapsed/2.55) :
                        f.move==SCRoamEmerge ? ramp(0.,.215,f.elapsed/2.15) : 0.;
    const double gather=f.move==SCRoamDive ? 1.-ramp(.742,1.,f.elapsed/2.55) :
                        f.move==SCRoamEmerge ? ramp(.072,.35,f.elapsed/2.15) : 0.;
    const double span=small?.357:spring?.368:low?.375:model.species==SCSpeciesCat?.372:.382;
    const double angle=1.368*dir;
    const double c=std::cos(angle),s=std::sin(angle);
    const double front=1.-dir*dir;
    Pose p=model.edits?model.at(SCIdle,0.,false):model.standing;
    p.offset=p.pivot=p.turn={};
    const double stretch=.036*std::sin(phase+.74)+(spring?.073*std::sin(beat-.82):0.);
    p.shiftChest({.053*drift,-.06-stretch,-bounce*weight-(spring||small?.092:.157)*crouch});
    p.shiftHip({-.046*drift,.057+stretch,-bounce*.82*hipLoad-(spring||small?.065:.109)*gather});
    p.back.x-=.02*drift;
    p.back.z+=.026*std::sin(footfall-.51)-.025*crouch;
    p.bodyTwist+=5.3*drift;
    p.haunchTwist-=4.4*drift;
    const double nod=std::sin(footfall+.5);
    p.head=p.head+V3{.031*drift,-.112-.038*nod-.051*crouch,
                     -.62*bounce*nod-.182*crouch+(small?.05:0.)};
    p.face.x=1.+3.5*weight+1.43*std::cos(clock*2.3)+6.*crouch;
    p.face.y=-3.6*drift;
    p.face.z=-dir*(model.dog?18.:27.)+2.7*std::sin(phase-.63);
    for (int j=0;j<2;++j) {
        const double side=j?-1.:1.;
        const double earBeat=std::sin(footfall+.39*side-.69);
        const double flick=ramp(.76,.998,std::cos(clock*2.4+side*1.36));
        const double hinge=(1.-.31*model.earFold)*(model.earDrop>.58?-.69:1.);
        p.ears[j].x+=hinge*(4.6*earBeat+11.4*flick-23.*crouch-9.*side*dir);
        p.ears[j].y+=side*(5.7+1.8*drift);
        p.ears[j].z+=side*(5.5*earBeat-7.1*flick);
        for(int leg : {j,j+2}) {
            const bool fore=leg<2;
            const auto contact=foot(beat,model.species,fore,side,dir);
            const double advance=contact.reach/span;
            // Convert stride to the floor plane. No vertical creep from
            // camera perspective while the foot is bearing weight.
            const double apart=side*(.32+.056*contact.lift);
            const double x=apart+dir*c*advance;
            const double base=fore?-.648:.626;
            const double y=base-(dir*s+.52*front)*advance;
            const double arc=spring?.395:small?.214:heavy?.279:.333;
            const double height=(fore?.169:.164)+arc*contact.lift;
            auto &limb=p.legs[leg];
            const V3 goal{x,y,height};
            p.shiftPaw(leg,goal-limb.paw);
            limb.toe={17.*contact.flex,0.,side*(fore?-3.:2.)};
            const double carry=advance*dir*s;
            limb.root.y-=.19*carry;
            limb.root.z-=.034*contact.load;
            limb.bend.y-=.085*carry+(fore?-.094:.073)*contact.lift;
            limb.bend.z+=.021*contact.lift-.04*contact.load;
            if(!fore) limb.hock.y+=.053*contact.flex;
        }
    }
    sweep(p,model,beat,clock,dir,gather);
    Bones bones{};
    solve(r,p,bones);
    skin(r,bones,out.skin);
    out.anchor={0.,.165};
    out.boneCount=r.count;
    out.span=span;
    out.yaw=angle;
    out.elevation=.242;
    out.head={span*(p.head.x*c-p.head.y*s),
              -span*((p.head.x*s+p.head.y*c)*std::sin(out.elevation)+p.head.z*std::cos(out.elevation))};
    out.expressionClip=SCWalk;
    out.expressionPhase=phase/tau-std::floor(phase/tau);
    return true;
}
} // namespace shadow::underwalk
