// Standalone skeletal checks. Build against Sources/ShadowCore as for Motion051.cpp.
// Run with one .cat file or the complete Assets/Cats/*.cat collection.
#include "Model.hpp"
#include "Follow.hpp"
#include "TrailActing.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>

using namespace shadow;
namespace {
int poses=0,events=0;
double floorMin=100, worstHead=0, worstPaw=0;
V3 joint(const SCModel &m,const SCPortrait &pose,int slot) {
    const V3 v=m.rig.rest[slot].at;
    const float *p=pose.skin[slot];
    return {p[0]*v.x+p[1]*v.y+p[2]*v.z+p[3],p[4]*v.x+p[5]*v.y+p[6]*v.z+p[7],
            p[8]*v.x+p[9]*v.y+p[10]*v.z+p[11]};
}
// Nominal world durations, including the longer entry and wake clips.
// Mid-air tests also simulate interrupted landings at arbitrary phases.
constexpr double seconds[]={1,1.45,1.8,1.95,.85,1.48,5.1,2.8,4.3,3.65,3.25,11.5,
    1.74,3.84,1.02,2.7,4.15,6.85,10.5,9.75,3.15,2.85,2.6,2.5};
static_assert(sizeof(seconds)/sizeof(*seconds)==SCLiveEventCount,"add a sample for the new gesture");
SCLivingActor sample(int event,double side,double t) {
    SCLivingActor f{};
    f.event=event;
    f.lead=side>0;
    const double duration=event<SCLiveEventCount?seconds[event]:1.;
    f.side=side;
    f.eventPhase=t;
    f.visible=f.driven=1;
    f.opacity=1.;
    f.yaw=side*1.13;
    f.size=108.;
    f.ground={-350.5,125.25};
    f.phase=t;
    switch (event) {
    case SCLivePet:f.clip=SCPurr;break;
    case SCLiveLift:f.move=SCLiveHeld; f.lift=65.*std::sin(t*pi);break;
    case SCLiveToss: case SCLiveJump: case SCLiveFall:
        f.move=SCLiveAir;
        f.ground.x+=180.*side*t;
        f.lift=74.*4*t*(1.-t);
        break;
    case SCLiveChase:case SCLiveZoomies: case SCLiveMimic:case SCLiveTunnel:
        f.move=event==SCLiveTunnel?SCLiveWalk:SCLiveRun;
        f.clip=event==SCLiveTunnel?SCWalk:SCRun;
        f.phase=std::fmod(duration*2.*t,1.);
        f.velocity.x=side*(event==SCLiveTunnel?91.:232.);
        f.ground.x+=f.velocity.x*t*duration;
        break;
    case SCLiveCuddle:f.clip=SCSit;f.yaw=.29*side;break;
    case SCLiveGroom:f.clip=f.lead?SCGroom:SCSit;break;
    case SCLiveSleepTogether:case SCLiveBed:case SCLiveBoxNap:
        f.yaw=.29*side;
        if (t<.14) { f.clip=SCLower;f.phase=t/.14; }
        else if(t<.31) {f.clip=SCLie;f.phase=(t-.14)/.17;}
        else if(t<.84) {f.clip=SCSleep;f.phase=std::fmod((t-.31)*duration/3.6,1.);}
        else {f.clip=SCWake;f.phase=(t-.84)/.16;}
        break;
    case SCLiveKnock:f.clip=side>0?SCLeft:SCRight;break;
    case SCLiveDizzy:
        f.clip=t<.69?SCRun:SCWobble;
        f.yaw=wrap(tau*3.*ramp(.03,.68,t));
        f.phase=t<.69?std::fmod(6.*ramp(.03,.68,t),1.):(t-.69)/.31;
        break;
    case SCLiveStartle:f.lift=20.*std::max(0.,1.-std::pow((t-.385)/.265,2));break;
    case SCLiveEat:f.clip=SCEat;break;
    case SCLiveScratch:f.clip=SCKnead;break;
    default:break;
    }
    f.anchor={f.ground.x,f.ground.y-f.lift};
    return f;
}
void check(const SCModel &m,const SCLivingActor &f,const SCPortrait &p,const SCOutput &o) {
    assert(p.boneCount==m.rig.count && p.markCount>=0 && p.markCount<=SCMarkLimit);
    assert(p.anchor.x==f.anchor.x && p.anchor.y==f.anchor.y && o.anchor.x==p.anchor.x && o.anchor.y==p.anchor.y);
    assert(std::abs(wrap(p.yaw-f.yaw))<1.e-6 && p.lift==0. && o.lift==0.);
    assert(o.clip==f.clip && p.expressionClip==f.clip && std::abs(p.expressionPhase-f.phase)<1.e-6);
    assert(p.span>0 && std::isfinite(p.head.x+p.head.y));
    for(int k=0;k<p.boneCount;++k) for(float v:p.skin[k]) assert(std::isfinite(v)&&std::abs(v)<9.);
    for(int k=0;k<p.poolCount;++k) for(float v:p.pools[k]) assert(std::isfinite(v));
    for(int k=0;k<p.markCount;++k) {
        auto &a=p.marks[k];
        assert(a.kind>=0&&a.kind<SCMarkKindCount&&a.alpha>0&&a.alpha<=1.);
        assert(std::isfinite(a.at.x+a.at.y+a.angle+a.size));
    }
    for(float b:p.blink) assert(b>=0&&b<=1);
    assert(p.face.jaw>=0.f && p.face.jaw<=1.f);
    for(int i=0;i<4;++i) {
        int slot=i<2?m.rig.hand[i]:m.rig.foot[i-2];
        const auto height=joint(m,p,slot).z+f.lift/p.span-(i<2?.169:.164);
        floorMin=std::min(floorMin,height);
        assert(height>-.013);
    }
    ++poses;
}
void show(const SCModel &m,int event,double side) {
    SCCompanion *c=sc_create(27);
    sc_use_model(c,&m);
    SCOptions o=sc_defaults();
    SCPortrait p{},last{};
    double peak=0;
    const int steps=int(std::ceil(60.*seconds[event]));
    for (int k=0;k<=steps;++k) {
        auto f=sample(event,side,k/double(steps));
        f.species=m.species;
        double now=1.+k/60.;
        auto out=sc_living_act(c,o,&f,now);
        sc_portrait(c,&p);
        check(m,f,p,out);
        if (k) {
            const auto diff=[&](int bone){return length(joint(m,p,bone)-joint(m,last,bone));};
            const double head=diff(m.rig.head);
            const double paw=std::max(diff(m.rig.hand[0]),diff(m.rig.hand[1]));
            worstHead=std::max(worstHead,head);
            worstPaw=std::max(worstPaw,paw);
            peak=std::max({peak,head,paw});
        }
        if (k==steps/2) {
            SCPortrait duplicate{};
            sc_living_act(c,o,&f,now);
            sc_portrait(c,&duplicate);
            assert(std::memcmp(&p,&duplicate,sizeof p)==0);
        }
        last=p;
    }
    assert(peak>.0005);
    // A normal pointer frame can interrupt any event, followed by a new
    // rehearsal, without replaying a special effect or leaving a stale yaw.
    SCInput in{};
    in.now=1.1+steps/60.;in.scale=1;in.screen={-2000.,-2000.,4000.,4000.};
    in.pointer={-300,120};
    auto out=sc_step(c,o,in);
    assert(out.hotspot.x==in.pointer.x && out.hotspot.y==in.pointer.y);
    sc_act(c,o,SCIdle,.1,in.pointer,0.,in.now+.1);
    sc_portrait(c,&p);
    assert(p.expressionClip==SCIdle && p.markCount==0);
    sc_destroy(c);
    ++events;
}
void roles(const SCModel &m) {
    for (double side:{-1.,1.}) {
        for (int lead:{0,1}) {
            auto f=sample(SCLiveGroom,side,.29);
            f.clip=lead?SCGroom:SCSit;
            f.lead=lead;
            auto *c=sc_create(41);
            sc_use_model(c,&m);
            sc_living_act(c,sc_defaults(),&f,.1);
            SCPortrait pose{};
            sc_portrait(c,&pose);
            // Licking belongs to the initiator, even from screen right.
            if (lead) assert(pose.face.articulation<-.9 && pose.face.jaw>.5);
            else assert(pose.blink[0]>.9 && pose.blink[1]>.9);
            sc_destroy(c);
        }
    }
    // Holding still freezes the event clock at .55, not the loose paws.
    auto f=sample(SCLiveLift,1.,.55);
    auto *c=sc_create(39);
    sc_use_model(c,&m);
    sc_living_act(c,sc_defaults(),&f,.1);
    SCPortrait first{},next{};
    sc_portrait(c,&first);
    for(int i=1;i<=16;++i) sc_living_act(c,sc_defaults(),&f,.1+i/60.);
    sc_portrait(c,&next);
    assert(length(joint(m,first,m.rig.hand[0])-joint(m,next,m.rig.hand[0]))>.02);
    assert(next.anchor.y==first.anchor.y);
    sc_destroy(c);
}
void secondary(const SCModel &m) {
    // The tail links must preserve their actual authored lengths, including
    // short and ringed bodies. Verify convergence after abruptly stopping.
    for (double hz:{30.,120.}) {
        BrushSpring spring;
        for(int i=0;i<3*hz;++i) {
            Pose p=m.standing;
            const double energy=i<hz?1.:0.;
            spring.apply(p,m,1./hz,energy,energy,energy);
            V3 last{},original{};
            for (int j=0;j<tailJoints;++j) {
                const V3 rest=m.standing.tail[j];
                assert(std::abs(length(p.tail[j]-last)-length(rest-original))<1.e-7);
                last=p.tail[j];
                original=rest;
            }
        }
        assert(std::abs(spring.tip)+std::abs(spring.root)<.0001);
    }
}
} // namespace

int main(int argc,char **argv) {
    if (argc<2) return 2;
    for (int j=1;j<argc;++j) {
        auto *m=sc_model_open(argv[j]);
        if (!m) { std::fprintf(stderr,"Could not open model %s\n",argv[j]);return 2; }
        for(int id=SCLivePet;id<SCLiveEventCount;++id)
            for(double side:{-1.,1.}) show(*m,id,side);
        roles(*m);
        secondary(*m);
        sc_model_close(m);
    }
    assert(worstHead<.18 && worstPaw<.36);
    auto *c=sc_create(7);
    auto f=sample(SCLiveNone,1,.01);
    f.anchor.x=std::numeric_limits<double>::infinity();
    assert(sc_living_act(c,sc_defaults(),&f,1.).tile==0.);
    assert(sc_living_act(c,sc_defaults(),nullptr,1.).tile==0.);
    f=sample(SCLiveEventCount,1,.1);
    assert(sc_living_act(c,sc_defaults(),&f,1.).tile==0.);
    sc_destroy(c);
    std::printf("%d pets · %d events · %d poses · minimum contact %.5f · maximum head step %.5f · paw step %.5f\n",
                argc-1,events,poses,floorMin,worstHead,worstPaw);
    return 0;
}
