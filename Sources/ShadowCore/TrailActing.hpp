#pragma once
#include "Expressions.hpp"
#include "Follow.hpp"

// Secondary motion during ordinary cursor pursuit. Only the joints move.
// A sharp turn changes the shoulder line before the pelvis. The neck
// absorbs a share of the footfalls so the eyes can stay on the pointer.
namespace shadow {
// Two damped coordinates transmit a whip from the rump to the brush.
// Use link rotations so even a corkscrew or half-length plume retains each
// segment and its skinning weights. The resting pose costs no integration.
struct BrushSpring {
    double root=0, rootRate=0, tip=0, tipRate=0, phase=0;

    void apply(Pose &p,const SCModel &m,double dt,double bank,double drive,double active) {
        if (m.tailLength<=1) return;
        const bool fluffy=m.species==SCSpeciesFox||m.species==SCSpeciesSkunk||
                          m.species==SCSpeciesSquirrel||m.species==SCSpeciesRedPanda;
        const bool puppy=m.species==SCSpeciesDog;
        const bool nimble=m.species==SCSpeciesCat||m.species==SCSpeciesFerret;
        const double frequency=puppy?2.15:nimble?1.47:1.17;
        phase+=frequency*dt*active;
        phase-=std::floor(phase);
        const double motion=std::abs(root)+std::abs(tip)+std::abs(rootRate)+std::abs(tipRate);
        if (motion<.0001&&active+std::abs(bank)+std::abs(drive)<.0001) return;
        const double want=(puppy?.28:fluffy?.095:.136)*active*std::sin(tau*phase)
                         -bank*(fluffy?.29:.23);
        const double response=fluffy?18.:puppy?30.:nimble?25.:22.;
        const int n=std::max(1,int(std::ceil(dt*150.)));
        const double h=dt/n;
        for (int i=0;i<n;++i) {
            rootRate+=((want-root)*response*response-1.46*response*rootRate)*h;
            root+=h*rootRate;
            tipRate+=((root-tip)*.58*response*response-1.04*response*tipRate)*h;
            tip+=h*tipRate;
        }
        // Use a common anatomical axis measured on the resting plume. A
        // kink through the horizontal cannot flip a single tip's rotation.
        const auto base=m.standing.tail[std::min(m.tailLength-1,5)];
        const double norm=std::hypot(base.z,base.y);
        const double rise=norm>1.e-6?base.z/norm:0.;
        const double back=norm>1.e-6?base.y/norm:1.;
        V3 before{},bent{};
        for (int i=0;i<tailJoints;++i) {
            const double k=std::min(1.,(i+1.)/m.tailLength);
            const double wave=mix(root,tip,k)*(.18+.82*k);
            const double a=(nimble?.18:.12)*drive*k;
            const double cs=std::cos(wave),sn=std::sin(wave);
            const double co=std::cos(a),si=std::sin(a);
            const auto v=p.tail[i]-before;
            const double y=v.y*co-v.z*si,z=v.y*si+v.z*co;
            before=p.tail[i];
            const double along=back*y+rise*z;
            const double sideways=v.x*cs+along*sn;
            const double change=along*(cs-1.)-v.x*sn;
            bent=bent+V3{sideways,y+back*change,z+rise*change};
            p.tail[i]=bent;
        }
    }
};
struct TrailActing {
    BrushSpring brush;
    V3 previousHead{},previousAngles{};
    double effort=0, drive=0, bank=0, rear=0, glance=0, chase=0;
    double blink=1, quiet=0;
    bool ready=false;
    void animate(Pose &p,Expression &face,const SCModel &m,double dt,
                 double pace,double turning,bool moving,bool allowed) {
        if (!allowed) { *this={}; return; }
        if (!ready) {
            ready=true;
            previousHead=p.head;
            previousAngles=p.face;
            effort=pace;
        }
        const double active=moving?ramp(8.,66.,pace):0.;
        chase+=(active-chase)*closing(dt,moving?.065:.112);
        const double rush=ramp(102.,388.,pace);
        // Bounded lag measures acceleration even from coalesced pointer
        // events. A long sweep settles back to neutral at constant speed.
        effort+=(pace-effort)*closing(dt,.125);
        drive+=(std::tanh((pace-effort)/126.)-drive)*closing(dt,.051);
        const double corner=std::tanh(turning*.156)*(.37+.63*chase);
        bank+=(corner-bank)*closing(dt,.067);
        rear+=(bank-rear)*closing(dt,.108);
        glance+=(corner-glance)*closing(dt,.024);
        blink+=dt;
        quiet+=dt;
        // One short staggered blink on a strong stop or change of direction.
        // It cannot repeat within a turn, or replace an authored wink.
        if (quiet>1.86 && chase>.39 && (drive<-.53||std::abs(bank)>.72) &&
            p.blink[0]<.25 && p.blink[1]<.25) {
            blink=quiet=0.;
        }
        const bool soft=m.species==SCSpeciesBear||m.species==SCSpeciesRedPanda;
        const bool small=m.species==SCSpeciesHamster||m.species==SCSpeciesGuineaPig;
        const bool spring=m.species==SCSpeciesRabbit||m.species==SCSpeciesSquirrel;
        const bool eager=m.species==SCSpeciesDog||m.species==SCSpeciesFerret;
        const double weight=soft?1.13:small?.72:spring?.89:1.;
        const double press=std::abs(drive)*weight;
        const double lean=bank*weight;
        p.shiftChest({.063*lean,-.029*drive,-.051*press-.012*std::abs(lean)});
        p.shiftHip({-.031*rear,.027*drive,-.036*press});
        p.bodyTwist+=6.8*lean;
        p.haunchTwist-=4.2*rear;
        p.squeeze+=.016*press;
        p.head=p.head+V3{.046*lean,-.034*drive,-.039*press};
        p.face.z+=4.8*glance;
        p.face.x+=2.2*drive-2.6*chase;
        p.face.y-=6.5*lean;
        const double hold=chase*(spring?.38:soft?.72:.60);
        previousHead=previousHead+(p.head-previousHead)*closing(dt,soft?.047:.037);
        previousAngles=previousAngles+(p.face-previousAngles)*closing(dt,.026);
        p.head.z+=hold*(previousHead.z-p.head.z);
        p.head.y+=.44*hold*(previousHead.y-p.head.y);
        p.face.x+=hold*(previousAngles.x-p.face.x);
        p.face.y+=.69*hold*(previousAngles.y-p.face.y);
        p.gaze.x=std::clamp(p.gaze.x+.28*glance,-1.,1.);
        for (int i=0;i<2;++i) {
            const double u=blink-(i?.012:0.);
            const double blinkNow=ramp(.002,.052,u)*(1.-ramp(.071,.167,u));
            p.blink[i]=std::max(p.blink[i],blinkNow);
            const double side=i?-1.:1.;
            p.ears[i].x-=(m.earDrop>.5?4.1:6.2)*rush*chase+3.7*drive;
            p.ears[i].z+=side*(2.45*press)+6.6*(glance-rear);
        }
        brush.apply(p,m,dt,bank,drive,chase);
        const double looking=std::abs(glance)*.43+press*.27;
        face.shine=std::min(1.,face.shine+.21*chase+.36*looking);
        face.widen=std::min(1.,face.widen+.36*looking);
        face.joy=std::min(1.,face.joy+(eager?.24:.11)*chase);
        face.pupil=std::clamp(face.pupil+.35*looking,-1.,1.);
    }
};
} // namespace shadow
