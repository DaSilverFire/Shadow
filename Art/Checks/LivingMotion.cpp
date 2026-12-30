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
    1.74,3.84,1.02,2.7,4.15,6.85,10.5,9.75,3.15,2.85,2.6,2.5,5.4,
    3.,4.6,3.5,4.2,2.65,4.2,3.4,3.25,4.8,2.8};
static_assert(sizeof(seconds)/sizeof(*seconds)==SCLiveEventCount,"add a sample for the new gesture");
SCLivingActor sample(int event,double side,double t,int leader=-1) {
    SCLivingActor f{};
    f.event=event;
    f.lead=leader<0?side>0:leader;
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
    case SCLiveTag:case SCLiveChase:case SCLiveZoomies: case SCLiveMimic:case SCLiveTunnel:
        f.move=event==SCLiveTunnel?SCLiveWalk:SCLiveRun;
        f.clip=event==SCLiveTunnel?SCWalk:SCRun;
        f.phase=std::fmod(duration*2.*t,1.);
        f.velocity.x=side*(event==SCLiveTunnel?91.:232.);
        f.ground.x+=f.velocity.x*t*duration;
        break;
    case SCLiveHighFive: {
        f.partner=f.lead?1:0;
        f.yaw=1.34*side;
        const double hit=ramp(.28,.42,t)-ramp(.44,.54,t)+ramp(.56,.67,t)-ramp(.69,.84,t);
        f.ground.x-=side*(.565-.065*hit)*f.size;
        break;
    }
    case SCLiveLeapfrog: {
        f.partner=f.lead?1:0;
        const double pass=ramp(.16,.40,t)-ramp(.60,.84,t);
        const double turn=ramp(.405,.512,t)-ramp(.844,.964,t);
        const double u=std::clamp((t-(f.lead?.16:.60))/.24,0.,1.);
        f.yaw=side*1.33*(1.-2.*turn);
        f.ground.x+=side*1.49*f.size*(pass-.5);
        f.lift=.92*f.size*4.*u*(1.-u);
        break;
    }
    case SCLiveLedgePeek:
        f.move=SCLivePerch; f.ledge=7;
        f.yaw=side*(.25+.27*std::sin(tau*t));
        break;
    case SCLiveBalance: {
        const double walk=.53*ramp(.115,.53,t)+.47*ramp(.603,.84,t);
        f.yaw=side*(1.19-.87*ramp(.75,.95,t));
        f.ledge=7;
        f.ground.x+=side*2.*f.size*walk;
        if ((t>.115&&t<.53)||(t>.603&&t<.84)) {
            f.move=SCLiveWalk; f.clip=SCWalk;
            f.phase=std::fmod(2.*walk/.43,1.);
            f.velocity.x=side*94.;
        } else f.move=SCLivePerch;
        break;
    }
    case SCLivePounce: {
        const double u=std::clamp((t-.34)/.26,0.,1.);
        f.yaw=side*(1.20-.96*ramp(.64,.95,t));
        f.ground.x+=side*f.size*(2.05*ramp(0.,1.,u)-.42*ramp(.03,.30,t));
        f.lift=.39*f.size*4.*u*(1.-u);
        break;
    }
    case SCLiveOrbit: {
        const double u=std::clamp((t-(t<.45?.22:.60))/.1,0.,1.);
        const double a=2.*tau*ramp(.088,.883,t);
        f.yaw=wrap(side*a);
        f.ground.x-=side*.91*f.size*std::cos(a);
        f.ground.y+=.41*f.size*std::sin(a);
        f.lift=.14*f.size*4.*u*(1.-u);
        if (t>.088&&t<.883) {
            f.clip=SCRun; f.move=SCLiveRun;
            f.phase=std::fmod(8.*t,1.);
            f.velocity={side*245.*std::sin(a),111.*std::cos(a)};
        }
        break;
    }
    case SCLiveClimb: case SCLiveSlide: {
        const bool slide=event==SCLiveSlide;
        const double cross=slide?1.-ramp(.11,.25,t):ramp(.76,.925,t);
        double down=.45*(1.-cross);
        for(int i=0;i<4 && !slide;++i) down+=.2075*(1.-ramp(.16+.15*i,.31+.15*i,t));
        if (slide) down+=.83*(.21*ramp(.25,.40,t)+.36*ramp(.40,.61,t)+.43*ramp(.61,.78,t));
        f.move=SCLivePerch;
        f.yaw=side*(1.34-.96*ramp(slide?.712:.89,slide?.837:1.,t));
        f.lift=(slide?.14:.29)*f.size*4.*cross*(1.-cross);
        f.ground.x+=side*f.size*(.85*cross-.42);
        f.ground.y+=down*f.size;
        break;
    }
    case SCLiveDuet:
        f.partner=f.lead?1:0;
        f.yaw=.24*side;
        f.ground.x-=.60*side*f.size;
        for(int k=0;k<4;++k) {
            const double beat=.22+.2*k;
            const double u=std::clamp((t-beat+.072)/.144,0.,1.);
            f.lift+=.198*f.size*4.*u*(1.-u);
            f.ground.x+=(k%2?1.:-1.)*.104*side*f.size*(ramp(beat-.09,beat,t)-ramp(beat,beat+.09,t));
        }
        break;
    case SCLiveBoop: {
        const double meet=ramp(.18,.448,t)-ramp(.472,.665,t);
        const double recoil=ramp(.50,.69,t)-ramp(.69,.90,t);
        f.partner=f.lead?1:0;
        f.yaw=1.34*side;
        f.ground.x-=side*(.67-.17*meet+.053*recoil)*f.size;
        break;
    }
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
// Start each measured pose on a new engine. This tests the actual output
// bones at a named beat, independently of the preceding frame rate.
SCPortrait at(const SCModel &m,int event,double side,double t,bool lead=true,int nature=SCLiveNatural) {
    auto f=sample(event,side,t,lead);
    f.personality=nature;
    f.species=m.species;
    f.phase=.19;
    auto *c=sc_create(51);
    sc_use_model(c,&m);
    auto out=sc_living_act(c,sc_defaults(),&f,1.);
    SCPortrait p{};
    sc_portrait(c,&p);
    check(m,f,p,out);
    sc_destroy(c);
    return p;
}
double minTouch=1.,maxTouch=0.;
int contacts=0;
// Outermost visible point of a strongly weighted part, in units of the
// actor's size. Include the other influences when projecting its surface.
SCPoint edge(const SCModel &m,const SCPortrait &p,int bone,double side,double size=108.) {
    SCPoint tip{};
    const double cs=std::cos(p.yaw),sn=std::sin(p.yaw);
    for (int i=0;i<m.mesh.vertexCount;++i) {
        const auto &v=m.mesh.vertices[i];
        if (v.bones[0]!=bone || v.weights[0]<190) continue;
        double x=0,y=0,z=0;
        for(int j=0;j<4;++j) if (v.weights[j]) {
            const float *b=p.skin[v.bones[j]];
            const auto *a=v.position;
            x+=v.weights[j]*(b[0]*a[0]+b[1]*a[1]+b[2]*a[2]+b[3])/255.;
            y+=v.weights[j]*(b[4]*a[0]+b[5]*a[1]+b[6]*a[2]+b[7])/255.;
            z+=v.weights[j]*(b[8]*a[0]+b[9]*a[1]+b[10]*a[2]+b[11])/255.;
        }
        const double u=side*(x*cs-y*sn)*p.span/size;
        if (u>tip.x) tip={u,((x*sn+y*cs)*depth+z*upright)*p.span/size};
    }
    return tip;
}
void touch(const SCModel &m,double side,bool lead,double beat) {
    const int pad=m.rig.hand[side>0?ForeRight:ForeLeft];
    auto p=at(m,SCLiveHighFive,side,beat,lead,lead?SCLiveShy:SCLiveCurious);
    const auto wrist=joint(m,p,pad);
    const double cs=std::cos(p.yaw), sn=std::sin(p.yaw);
    const double projected=side*(cs*wrist.x-sn*wrist.y)*p.span/108.;
    assert(std::abs(projected-.4492)<.001);
    assert(std::abs(wrist.z-(beat<.5?1.029:1.191))<.001);
    const double extent=edge(m,p,pad,side).x;
    minTouch=std::min(minTouch,extent);
    maxTouch=std::max(maxTouch,extent);
    assert(extent>.50&&extent<.52);
    ++contacts;
}
// Also run the real approach. Even a correct pose can miss if the last
// walking step stopped short or the smaller partner aims too low.
void meeting(const SCModel &m,int event) {
    const bool boop=event==SCLiveBoop;
    const int count=boop?1:2;
    for (int leader:{0,1}) {
        SCLivingWorld *world=sc_living_new(27);
        SCDisplay screen{-720,-480,1440,960};
        SCLivingPet pets[2]={{1,{-141,121},108.,m.species,SCLiveShy},
                             {2,{217,159},91.,m.species,SCLiveCurious}};
        SCLivingInput in{};
        in.screens=&screen; in.screenCount=1; in.pets=pets; in.petCount=2;
        SCLivingActor actors[SCLivePetLimit]{};
        SCLivingProp props[SCLivePropLimit]{};
        SCCompanion *pair[]={sc_create(31),sc_create(32)};
        for(auto *engine:pair) sc_use_model(engine,&m);
        sc_living_step(world,&in,actors,props);
        sc_living_force(world,event,leader,1-leader,0);
        int hits=0;
        for(int k=1;k<=480 && hits<count;++k) {
            in.now=k/60.;
            sc_living_step(world,&in,actors,props);
            SCPoint points[2]{};
            const double beat=boop?.46:hits?.68:.43;
            const bool strike=actors[0].event==event && actors[0].eventPhase>=beat-.004;
            for(int j=0;j<2;++j) {
                const auto &f=actors[j];
                sc_living_act(pair[j],sc_defaults(),&f,in.now);
                if (!strike) continue;
                assert(f.event==event && std::abs(f.eventPhase-beat)<.006);
                SCPortrait p{};
                sc_portrait(pair[j],&p);
                if (boop) {
                    auto tip=edge(m,p,m.rig.head,f.side,f.size);
                    points[j]={f.anchor.x+f.side*f.size*tip.x,f.anchor.y-f.size*tip.y};
                    continue;
                }
                const auto pad=joint(m,p,m.rig.hand[f.side>0?ForeRight:ForeLeft]);
                const double cs=std::cos(p.yaw),sn=std::sin(p.yaw);
                points[j]={f.anchor.x+(cs*pad.x-sn*pad.y)*p.span,
                           f.anchor.y-((sn*pad.x+cs*pad.y)*depth+pad.z*upright)*p.span};
            }
            if (strike) {
                assert(std::abs(points[0].y-points[1].y)<(boop?2.25:1.));
                const double separation=(points[1].x-points[0].x)/(pets[0].size+pets[1].size);
                if (boop) assert(separation>-.009 && separation<0.);
                else assert(separation>.050 && separation<.052);
                ++hits;
            }
        }
        assert(hits==count);
        for(auto *engine:pair) sc_destroy(engine);
        sc_living_free(world);
    }
}
int grips=0,boops=0,danceSteps=0;
void windowMoves(const SCModel &m,double side) {
    for(int k=0;k<4;++k) {
        const int hand=(k%2==0)==(side>0)?ForeRight:ForeLeft;
        const auto up=at(m,SCLiveClimb,side,.235+.15*k);
        const auto grip=edge(m,up,m.rig.hand[hand],side);
        const auto free=edge(m,up,m.rig.hand[hand^1],side);
        assert(grip.x>.42 && grip.x<.45 && free.x<.36);
        assert(edge(m,up,m.rig.head,side).x<.42);
        ++grips;
        const auto hop=at(m,SCLiveDuet,side,.22+.2*k);
        assert(joint(m,hop,m.rig.hand[hand^1]).z>joint(m,hop,m.rig.hand[hand]).z+.22);
        assert(joint(m,hop,m.rig.foot[hand]).z>joint(m,hop,m.rig.foot[hand^1]).z+.09);
        ++danceSteps;
    }
    for (double brake:{.405,.612}) {
        const auto down=at(m,SCLiveSlide,side,brake);
        for (int i=0;i<2;++i) {
            const auto pad=edge(m,down,m.rig.hand[i],side);
            assert(pad.x>.42 && pad.x<.45);
            ++grips;
        }
        assert(edge(m,down,m.rig.head,side).x<.42);
        assert(down.blink[0]>.5 && down.blink[1]>.5);
    }
    for (bool lead:{false,true}) {
        const auto meet=at(m,SCLiveBoop,side,.46,lead);
        const auto tip=edge(m,meet,m.rig.head,side);
        assert(std::abs(tip.x-.505)<.002 && std::abs(tip.y-.34)<.0001);
        const auto back=at(m,SCLiveBoop,side,.54,lead);
        assert(back.blink[0]>.98 && back.blink[1]>.98);
        ++boops;
    }
}
void playroom(const SCModel &m) {
    for(double side:{-1.,1.}) {
        windowMoves(m,side);
        // All the added landmarks must settle back onto the same base
        // pose at both ends, including the short tails and curled ears.
        for(int e=SCLiveHighFive;e<SCLiveEventCount;++e) {
            auto a=at(m,e,side,0.), b=at(m,e,side,1.);
            for(int i=0;i<a.boneCount;++i)
                for(int k=0;k<12;++k) assert(std::abs(a.skin[i][k]-b.skin[i][k])<1.e-5);
        }
        for(bool lead:{false,true}) {
            touch(m,side,lead,.43);
            touch(m,side,lead,.68);
            auto jump=at(m,SCLiveLeapfrog,side,lead?.28:.72,lead);
            auto duck=at(m,SCLiveLeapfrog,side,lead?.72:.28,lead);
            assert(joint(m,jump,m.rig.head).z>joint(m,duck,m.rig.head).z+.33);
            for(int i=0;i<2;++i) {
                assert(joint(m,jump,m.rig.foot[i]).z>.39);
                assert(joint(m,jump,m.rig.hand[i]).z>.39);
            }
            assert(duck.blink[0]>.90&&duck.blink[1]>.90);
        }
        const int i=side>0?ForeLeft:ForeRight;
        const auto hand=[&](const SCPortrait &p) {return joint(m,p,m.rig.hand[i]);};
        const auto lean=at(m,SCLiveLedgePeek,side,.339);
        const auto wave=at(m,SCLiveLedgePeek,side,.775);
        assert(hand(wave).z>hand(lean).z+.46 && wave.blink[i]>.90);
        assert(joint(m,wave,m.rig.head).z>joint(m,lean,m.rig.head).z+.31);
        const auto brace=at(m,SCLiveBalance,side,.558);
        assert(hand(brace).z>joint(m,brace,m.rig.hand[i^1]).z+.20);
        const auto crouch=at(m,SCLivePounce,side,.293);
        const auto spring=at(m,SCLivePounce,side,.40);
        const auto snatch=at(m,SCLivePounce,side,.691);
        assert(joint(m,spring,m.rig.head).z>joint(m,crouch,m.rig.head).z+.36);
        assert(hand(snatch).y<hand(crouch).y-.4);
        const auto chase=at(m,SCLiveOrbit,side,.42);
        for(double beat:{.27,.65}) {
            const auto hop=at(m,SCLiveOrbit,side,beat);
            assert(hand(hop).z>hand(chase).z+.13);
        }
        const auto skid=at(m,SCLiveOrbit,side,.881);
        assert(skid.blink[0]>.75&&skid.blink[1]>.75);
    }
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
        playroom(*m);
        meeting(*m,SCLiveHighFive);
        meeting(*m,SCLiveBoop);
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
    std::printf("%d pad contacts · projected reach %.5f to %.5f of size\n",contacts,minTouch,maxTouch);
    std::printf("%d wall grips · %d nose contacts · %d mirrored dance steps\n",grips,boops,danceSteps);
    return 0;
}
