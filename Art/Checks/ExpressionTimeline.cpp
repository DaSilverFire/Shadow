// Offline checks for three independent drawn features. No input or renderer.
// core=Sources/ShadowCore
// clang++ -std=c++17 -O2 -I "$core/include" -I "$core" "$core"/*.cpp Art/Checks/ExpressionTimeline.cpp -o /tmp/timeline
// /tmp/timeline Assets/Cats/*.cat
#include "ShadowCore.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using Keys = std::vector<SCExpressionKey>;
constexpr int neutral=SCExpressionNeutral, blink=SCExpressionBlink, joy=SCExpressionJoy;
constexpr int call=SCExpressionCall, sleepTrack=SCExpressionSleep;
int checks=0, stills=0, actors=0, live=0, cached=0;

void require(bool ok,const char *message) {
    if (!ok) throw std::runtime_error(message);
    ++checks;
}

SCExpressionSample sample(const SCPortrait &p,const Keys &keys) {
    return sc_expression_sample(&p,keys.data(),int32_t(keys.size()));
}
void expect(const SCPortrait &p,const Keys &keys,int index) {
    auto result=sample(p,keys);
    require(result.frame==index,"unexpected frame index");
    if (index>=0) {
        require(result.track==keys[index].track,"wrong source track");
        require(result.automatic==(keys[index].track==neutral),"wrong automatic motion flag");
    }
}

void synthetic() {
    SCPortrait p{};
    const Keys empty, base{{neutral,1}}, broken{{SCWalk,4}};
    require(sc_expression_sample(nullptr,base.data(),1).frame<0,"null portrait");
    require(sc_expression_sample(&p,nullptr,1).frame<0,"null keys");
    require(sc_expression_sample(&p,base.data(),-1).frame<0,"negative count");
    expect(p,empty,-1);
    expect(p,broken,-1);
    for (int track:{-6,int(SCClipCount),INT32_MIN,INT32_MAX})
        expect(p,{{neutral,2},{track,1}},-1);
    for (int duration:{-1,0,101,INT32_MIN,INT32_MAX})
        expect(p,{{neutral,2},{SCIdle,duration}},-1);
    expect(p,Keys(49,{neutral,100}),-1);
    p.expressionClip=SCClipCount;
    expect(p,base,-1);
    p.expressionClip=SCIdle;

    // 48 frames at the maximum duration. Exercise exact fractional
    // boundaries as well as first/last frames on both sides of a seam.
    const Keys longest(48,{neutral,100});
    for (int i=0;i<48;++i) {
        p.expressionPhase=i/48.;
        expect(p,longest,i);
        p.expressionPhase=std::nextafter((i+1)/48.,0.);
        expect(p,longest,i);
    }
    p.expressionPhase=1;
    expect(p,longest,0);
    p.expressionPhase=-.25;
    expect(p,longest,36);
    p.expressionPhase=2.25;
    expect(p,longest,12);
    p.expressionPhase=std::numeric_limits<double>::quiet_NaN();
    expect(p,longest,0);
    p.expressionClip=SCMeow;
    p.expressionPhase=1;
    expect(p,longest,47);
    p.expressionPhase=-.25;
    expect(p,longest,0);
    p.expressionPhase=.58;
    expect(p,{{neutral,58},{neutral,42}},1);

    // The three arrays are independent and retain their input order.
    const Keys eyes{{blink,1},{neutral,4},{SCWalk,3},{SCWalk,2},{sleepTrack,3}};
    const Keys nose{{neutral,1},{joy,2},{neutral,3}};
    const Keys mouth{{neutral,2},{call,1},{joy,1},{call,4}};
    p={};
    p.expressionClip=SCWalk;
    p.expressionPhase=.55;
    p.blink[0]=p.blink[1]=1;
    p.face.joy=.9f;
    expect(p,eyes,2); // Exact clip wins even during closure.
    expect(p,nose,1);
    expect(p,mouth,2);
    p.expressionPhase=.6;
    expect(p,eyes,3);
    p.expressionClip=SCMeow;
    expect(p,eyes,1);
    expect(p,nose,2);
    expect(p,mouth,3);
    p.expressionPhase=0;
    expect(p,mouth,1);
    p.expressionPhase=.20;
    expect(p,mouth,3);
    for (int id:{SCSleep,SCDream,SCResettle,SCBelly}) {
        p.expressionClip=id;
        expect(p,eyes,4);
        expect(p,mouth,0);
        expect(p,{{sleepTrack,3},{neutral,3},{id,1}},2);
    }
    p={};
    p.blink[0]=1;
    p.blink[1]=.33f;
    expect(p,eyes,1); // A wink or partial squint is not a two-eye blink.
    p.blink[1]=.99f;
    expect(p,eyes,0);
    p.face.joy=.84f;
    expect(p,{{neutral,1},{joy,1},{blink,1}},2);
    p.blink[0]=p.blink[1]=0;
    expect(p,{{neutral,1},{joy,1},{blink,1}},1);
    p.face.joy=0;
    const Keys lids{{neutral,1},{blink,1},{blink,2},{blink,1}};
    for (int direction:{1,-1}) for (int step=0;step<=100;++step) {
        int tick=direction==1 ? step : 100-step;
        p.blink[0]=p.blink[1]=float(tick)*.01f;
        if (tick==24 || tick==43 || tick==81) continue; // limits between float samples
        expect(p,lids,tick<24 ? 0 : tick<43 ? 1 : tick<81 ? 2 : 3);
    }
}

void metadata(const SCPortrait &p,int clip,double phase) {
    require(p.boneCount==48,"missing or changed bones");
    require(p.expressionClip==clip,"wrong clip");
    require(std::abs(p.expressionPhase-phase)<1.e-9,"wrong phase");
    for (float b:p.blink) require(b>=0 && b<=1,"bad lid closure");
}

void actions(const SCModel *pet) {
    std::unique_ptr<SCCompanion,decltype(&sc_destroy)> engine(sc_create(13),sc_destroy);
    sc_use_model(engine.get(),pet);
    double now=0;
    for (int clip=0;clip<SCClipCount;++clip) {
        Keys frames={{neutral,3},{clip,1},{joy,1},{clip,3}};
        for (double phase:{0.,.125,.25,.375,.875,1.,.625,.125}) {
            SCPortrait p{};
            sc_model_portrait(pet,clip,phase,-.47,108,&p);
            metadata(p,clip,phase);
            int index=phase<.25 || (phase==1 && sc_clip(clip).loops) ? 1 : 3;
            auto before=p;
            expect(p,frames,index);
            require(!std::memcmp(&before,&p,sizeof p),"sampling wrote to the portrait");
            ++stills;
            now+=.023;
            auto frame=sc_act(engine.get(),sc_defaults(),clip,phase,{400,250},-.47,now);
            sc_portrait(engine.get(),&p);
            metadata(p,frame.clip,frame.phase);
            expect(p,frames,index);
            ++actors;
        }
    }
    SCPortrait p{};
    const Keys preset{{neutral,1},{sleepTrack,2},{call,3},{joy,1},{blink,1}};
    sc_model_portrait(pet,SCSleep,.31,0,108,&p);
    expect(p,preset,1);
    require(p.blink[0]>.66 && p.blink[1]>.66,"asleep with open eyes");
    sc_model_portrait(pet,SCMeow,.3,0,108,&p);
    expect(p,preset,2);
    sc_model_beans(pet,1,0,108,&p);
    metadata(p,SCIdle,.062);
    sc_model_trick(pet,SCTrickHighFive,.8,-1,1.23,0,108,&p);
    metadata(p,SCIdle,.23);
    sc_model_flourish(pet,SCFlourishWave,.5,1,1.33,0,108,&p);
    metadata(p,SCIdle,.33);
    for (int end=0;end<=3;++end) {
        sc_model_sprint(pet,.74,.4,0,108,end,.3,&p);
        metadata(p,end?SCIdle:SCRun,.74);
    }
    SCRoamFrame visit{};
    visit.size=108;
    visit.move=SCRoamWalk;
    visit.clip=SCWalk;
    visit.phase=.33;
    sc_roam_pose(engine.get(),visit,sc_defaults(),now+.01,&p);
    metadata(p,SCWalk,.33);
}

void desktop(const SCModel *pet) {
    std::unique_ptr<SCCompanion,decltype(&sc_destroy)> engine(sc_create(97),sc_destroy);
    auto sim=engine.get();
    sc_use_model(sim,pet);
    sc_cursor_mode(sim,2);
    sc_nap_after(sim,5);
    SCInput in{};
    in.scale=1;
    in.pointer={700,450};
    in.screen={-3000,-2000,9000,6000};
    const Keys eyes{{neutral,1},{SCWalk,2},{SCWalk,3},{sleepTrack,1},{blink,1}};
    std::array<bool,SCClipCount> seen{};
    bool checkedNap=false;
    for (int i=0;i<950;++i) {
        in.now=i/60.;
        if (i>30 && i<115) in.pointer.x+=1.9;
        if (i>=115 && i<145) in.pointer.x+=32;
        if (i>750 && i<810) in.pointer.x-=10;
        in.pressed=i==64?SCPrimary:i==119?SCSecondary:i==222?SCMiddle:0;
        auto out=sc_step(sim,sc_defaults(),in);
        SCPortrait p{};
        sc_portrait(sim,&p);
        metadata(p,out.clip,out.phase);
        require(out.hotspot.x==in.pointer.x && out.hotspot.y==in.pointer.y,"pointer moved");
        seen.at(out.clip)=true;
        if (out.clip==SCWalk) expect(p,eyes,out.phase<.4 || out.phase==1 ? 1 : 2);
        if (out.clip==SCSleep) {
            expect(p,eyes,3);
            if (out.breath>0 && !checkedNap) {
                for (double progress:{0.,.92,.25,1.25,2.}) {
                    require(sc_foresee(sim,out.breath*progress,&p),"sleep cache unavailable");
                    double t=out.phase+progress;
                    metadata(p,SCSleep,t-std::floor(t));
                    expect(p,eyes,3);
                    ++cached;
                }
                checkedNap=true;
            }
        }
        ++live;
    }
    require(checkedNap,"no sleep cache check");
    for (int id:{SCIdle,SCWalk,SCRun,SCLeft,SCRight,SCBoth,SCSit,SCLie,SCSleep,SCWake})
        require(seen[id],sc_clip(id).key);
}
} // namespace

int main(int argc,char **argv) {
    if (argc<2) return 2;
    int index=0;
    try {
        synthetic();
        for (index=1;index<argc;++index) {
            std::unique_ptr<SCModel,decltype(&sc_model_close)> pet(sc_model_open(argv[index]),sc_model_close);
            require(bool(pet),"pet missing");
            actions(pet.get());
            desktop(pet.get());
        }
    } catch(const std::exception &error) {
        std::fprintf(stderr,"FAIL %s %s\n",argv[index],error.what());
        return 1;
    }
    std::printf("Expression timeline PASS: %d pets, %d stills, %d sc_act frames, %d live, %d cached, %d checks.\n",
                argc-1,stills,actors,live,cached,checks);
}
