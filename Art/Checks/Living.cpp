// Build from the repository root, no desktop or pet assets required:
// c++ -std=c++17 -O2 -I Sources/ShadowCore/include Sources/ShadowCore/Living.cpp Sources/ShadowCore/Atlas.cpp Art/Checks/Living.cpp -o /tmp/living
#include "Living.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
size_t checks=0, frames=0;
int event=0;
double size=0;
#define REQUIRE(condition) do { ++checks; if (!(condition)) { \
    std::fprintf(stderr,"Living check failed at line %d (event %d size %.0f frame %zu): %s\n", \
        __LINE__,event,size,frames,#condition); std::exit(1); } } while(0)

bool near(double a,double b) { return std::abs(a-b)<1.e-6; }
double distance(SCPoint a,SCPoint b) { return std::hypot(a.x-b.x,a.y-b.y); }
bool unit(double x) {return x>=-1.e-8 && x<=1.00000001;}
bool finite(SCPoint p) {return std::isfinite(p.x) && std::isfinite(p.y);}

struct Scene {
    SCLivingWorld *world;
    SCDisplay displays[8]{};
    SCRoamSurface windows[64]{};
    SCOutput normal{};
    SCLivingPet pets[3]{};
    SCLivingItem items[12]{};
    SCLivingInput in{};
    SCLivingActor a[3]{};
    SCLivingProp o[12]{};
    double s,h;
    Scene(double scale=94,int rate=60,uint64_t seed=482815) : world(sc_living_new(seed)),s(scale),h(1./rate) {
        REQUIRE(world);
        size=s;
        displays[0]={-7*s,-4*s,14*s,10*s};
        displays[1]={7*s,-2*s,14*s,10*s};
        windows[0]={700,{-4*s,.15*s,8*s,4*s},1};
        normal.anchor={-1.2*s,3.9*s};
        normal.opacity=1;
        normal.phase=.31;
        normal.nextTick=.023;
        pets[0]={10,normal.anchor,s,SCSpeciesCat,0};
        pets[1]={12,{2*s,3.8*s},s,SCSpeciesDog,0};
        pets[2]={14,{4*s,3*s},s,SCSpeciesFox,0};
        for (int k=0;k<12;++k)
            items[k]={uintptr_t(21+k),0,{(k%6-2.5)*s*1.21,s*(1.4+1.6*(k/6))},s,k%6+1,-1};
        items[6].ledge=700;
        items[6].anchor={-1.25*s,.15*s};
        in.screens=displays;
        in.screenCount=1;
        in.pets=pets;
        in.petCount=3;
        in.items=items;
        in.windows=windows;
        in.windowCount=1;
        in.pointer={.25*s,1.4*s};
        in.primary=&normal;
    }
    Scene(const Scene &)=delete;
    ~Scene() {sc_living_free(world);}
    void check() const {
        auto allowed=[&](SCPoint p) {
            for (int i=0;i<in.screenCount;++i) {
                auto &b=displays[i];
                if (p.x>=b.left && p.x<b.left+b.width && p.y>=b.top && p.y<b.top+b.height) return true;
            }
            return false;
        };
        for (int i=0;i<3;++i) if (a[i].visible) {
            auto &p=a[i];
            REQUIRE(!in.paused && i<in.petCount && pets[i].key && allowed(p.anchor));
            REQUIRE(finite(p.anchor) && finite(p.velocity) && finite(p.ground));
            REQUIRE(near(p.anchor.y,p.ground.y-p.lift) && p.lift>=0);
            REQUIRE(p.clip>=0 && p.clip<SCClipCount && unit(p.phase));
            REQUIRE(p.event>=0 && p.event<SCLiveEventCount && unit(p.eventPhase));
            REQUIRE(unit(p.opacity) && std::isfinite(p.yaw) && std::abs(p.yaw)<3.142);
            REQUIRE(p.personality>=0 && p.personality<=SCLiveCurious);
            REQUIRE(p.size==pets[i].size && p.species==pets[i].species);
            if (p.partner>=0) {
                REQUIRE(p.partner<3 && p.partner!=i);
                auto &mate=a[p.partner];
                REQUIRE(mate.visible && mate.partner==i && p.event==mate.event);
                REQUIRE(p.lead!=mate.lead);
                REQUIRE(near(mate.eventPhase,p.eventPhase) && near(p.side,-mate.side));
            }
            if (!p.driven) {
                REQUIRE(i==0 && in.primary && !p.event && p.clip==normal.clip);
                REQUIRE(distance(p.anchor,normal.anchor)<1.e-6 && p.phase==normal.phase);
            }
        }
        for (int j=0;j<12;++j) if (o[j].visible) {
            REQUIRE(!in.paused && j<in.itemCount && items[j].key==o[j].key && allowed(o[j].anchor));
            REQUIRE(unit(o[j].opacity) && unit(o[j].phase) && std::isfinite(o[j].angle));
            if (o[j].actor>=0) {
                REQUIRE(o[j].actor<3);
                auto &actor=a[o[j].actor];
                REQUIRE(actor.visible && actor.prop==o[j].key && actor.eventPhase==o[j].phase);
            }
        }
    }
    double tick() {
        ++frames;
        in.now+=h;
        double dt=sc_living_step(world,&in,a,o);
        REQUIRE(dt>0. && dt<=.25);
        check();
        in.pressed=0;
        return dt;
    }
    void play(double seconds) {
        for (int i=0;i<int(std::round(seconds/h));++i) tick();
    }
    void force(int action,int slot=0,int other=-1,uintptr_t prop=0) {
        event=action;
        sc_living_force(world,action,slot,other,prop);
    }
};

void performances(double s,int rate) {
    for (int e=SCLivePet;e<SCLiveEventCount;++e) {
        Scene f(s,rate);
        f.in.flags=SCLivePerches;
        f.in.petCount=2;
        f.in.itemCount=7;
        f.play(.40);
        int i=e==SCLiveDizzy ? 1 : 0;
        bool pair=(e>=SCLiveChase && e<=SCLiveSleepTogether) || e==SCLiveCompete || e==SCLiveTag || e==SCLiveHighFive || e==SCLiveLeapfrog || e==SCLiveBoop || e==SCLiveDuet;
        f.force(e,i,pair ? 1 : -1);
        bool seen=false,done=false,down=false,dream=false,wake=false,drop=false;
        bool fly=false,owned=false,entered=false;
        double phase=0;
        auto prev=f.a[i].anchor;
        for (int k=0;k<rate*18;++k) {
            if (e==SCLiveMimic) f.in.pointer.x=std::sin(k*f.h*2)*s;
            f.tick();
            auto &p=f.a[i];
            REQUIRE(p.visible);
            REQUIRE(distance(prev,p.anchor)<s*16*f.h);
            prev=p.anchor;
            if (p.event==e) {
                seen=true;
                REQUIRE(p.driven && p.eventPhase>=phase);
                phase=p.eventPhase;
                if (pair) REQUIRE(p.partner>=0);
                down|=p.clip==SCLower;
                dream|=p.clip==SCSleep;
                wake|=p.clip==SCWake;
                drop|=f.o[6].falling;
                fly|=p.lift>.02*s;
                for (auto &o:f.o) owned|=o.actor==i;
                entered|=p.opacity<.05;
            } else if (seen) {
                done=true;
                break;
            }
        }
        REQUIRE(seen && done);
        if (e==SCLiveBed || e==SCLiveBoxNap || e==SCLiveSleepTogether) REQUIRE(down && dream && wake);
        if (e==SCLiveKnock) REQUIRE(drop && owned);
        if (e>=SCLiveBoxNap && e<=SCLiveToy) REQUIRE(owned);
        if (e==SCLiveOrbit || e==SCLiveLeapfrog || e==SCLivePounce) REQUIRE(fly);
        if (e==SCLiveBalance || e==SCLiveLedgePeek || e==SCLiveClimb) REQUIRE(f.a[i].ledge==700);
        if (e==SCLiveSlide) REQUIRE(f.a[i].ledge==0);
        if (e==SCLiveDuet) REQUIRE(fly);
        if (e==SCLiveTunnel) REQUIRE(entered);
        if (e==SCLiveLift || e==SCLiveJump || e==SCLiveToss || e==SCLiveStartle) REQUIRE(fly);
        if (e==SCLiveJump) REQUIRE(f.a[0].ledge==700 && f.a[0].move==SCLivePerch);
    }
}

void ledges(double s) {
    Scene f(s);
    f.in.flags=SCLivePerches;
    f.in.petCount=1;
    f.in.itemCount=7;
    f.play(.35);
    f.force(SCLiveJump);
    f.play(1.7);
    REQUIRE(f.a[0].ledge==700 && f.o[6].ledge==700);
    double px=f.a[0].anchor.x, ox=f.o[6].anchor.x;
    for (int i=1;i<=48;++i) {
        f.windows[0].box.left+=.015*s;
        f.windows[0].box.top+=.01*s;
        f.tick();
        REQUIRE(near(f.a[0].anchor.y,f.windows[0].box.top));
        REQUIRE(near(f.a[0].anchor.x,px+i*.015*s));
        REQUIRE(near(f.o[6].anchor.x,ox+i*.015*s));
        REQUIRE(near(f.o[6].anchor.y,f.windows[0].box.top));
    }
    f.in.windowCount=0;
    f.tick();
    REQUIRE(f.a[0].event==SCLiveFall && !f.a[0].ledge && f.o[6].falling);
    f.in.flags=0;
    f.play(3.);
    REQUIRE(!f.a[0].driven && !f.o[6].falling && !f.o[6].ledge);
    REQUIRE(f.o[6].anchor.y>5*s);
    f.in.flags=SCLivePerches;
    f.in.windowCount=1;
    f.force(SCLiveJump);
    f.play(.3);
    f.in.windowCount=0;
    f.tick();
    REQUIRE(f.a[0].event==SCLiveFall);
}

void picking(double s,unsigned key) {
    Scene f(s);
    f.in.flags=SCLiveInteract;
    f.in.button=key;
    f.play(.4);
    auto p=f.a[1].anchor;
    f.in.pointer={p.x,p.y-.4*s};
    f.in.pressed=key==1?2:1;
    f.tick();
    REQUIRE(!f.a[1].event);
    f.in.pressed=key;
    f.tick();
    REQUIRE(f.a[1].event==SCLivePet && !f.a[0].driven);
    f.play(.2);
    f.in.held=key;
    f.play(.45);
    REQUIRE(f.a[1].event==SCLiveLift && f.a[1].move==SCLiveHeld);
    for (int j=0;j<15;++j) {
        f.in.pointer.x-=.07*s;
        f.in.pointer.y-=.03*s;
        f.tick();
    }
    REQUIRE(near(f.a[1].anchor.x,p.x-1.05*s));
    REQUIRE(f.a[1].lift>0);
    f.in.held=0;
    f.tick();
    REQUIRE(f.a[1].event==SCLiveToss && f.a[1].velocity.x<0);
    f.play(2.);
    REQUIRE(!f.a[1].event && !f.a[0].driven);
    f.in.pointer=f.a[0].anchor;
    f.in.pressed=f.in.held=key;
    f.play(.6);
    REQUIRE(f.a[0].driven && f.a[0].event==SCLiveLift);
    auto beforePause=f.a[1].anchor;
    f.in.paused=1;
    f.tick();
    REQUIRE(!f.a[0].visible && !f.a[1].visible);
    f.pets[1].anchor.x-=2*s; // spawning again would visibly move this friend
    f.in.now+=3600;
    f.in.paused=0;
    f.tick();
    REQUIRE(f.a[0].visible && !f.a[0].driven && !f.a[1].event);
    REQUIRE(distance(beforePause,f.a[1].anchor)<.01*s);
}

void crossings(double s) {
    for (int layout=0;layout<6;++layout) {
        Scene f(s);
        f.in.primary=nullptr;
        f.in.petCount=1;
        f.in.screenCount=2;
        if (layout==1) f.displays[1]={-21*s,-4*s,14*s,10*s};
        if (layout==2) f.displays[1]={-7*s,6*s,14*s,10*s};
        if (layout==3) f.displays[1]={-7*s,-14*s,14*s,10*s};
        if (layout==4) f.displays[1]={7*s,-10*s,14*s,10*s};
        if (layout==5) f.displays[1]={4*s,6*s,14*s,10*s};
        f.play(.31);
        auto prev=f.a[0].anchor;
        f.force(SCLiveZoomies);
        bool crossed=false;
        for (int j=0;j<6*60;++j) {
            f.tick();
            auto p=f.a[0].anchor;
            REQUIRE(distance(p,prev)<s*.15);
            prev=p;
            if (p.x>7.5*s || p.x< -7.5*s || p.y>6.5*s || p.y< -4.5*s) { crossed=true;break; }
        }
        if (!crossed) std::fprintf(stderr,"Cross layout %d stopped at %.2f, %.2f\n",layout,prev.x/s,prev.y/s);
        REQUIRE(crossed);
        f.in.screenCount=1;
        f.tick();
        REQUIRE(!f.a[0].visible);
        f.tick();
        REQUIRE(f.a[0].visible && f.a[0].opacity<.1 && !f.a[0].event);
        f.in.screenCount=2;
        f.displays[1].left=7.04*s;
        f.force(SCLiveZoomies);
        for (int j=0;j<480;++j) {
            f.tick();
            REQUIRE(std::abs(f.a[0].anchor.x)<7*s);
        }
    }
}

void behavior(double s) {
    Scene f(s);
    f.in.petCount=1;
    f.in.itemCount=1;
    f.in.windowCount=0;
    f.in.flags=SCLiveAutoEvents;
    f.play(7.);
    REQUIRE(f.a[0].event==SCLiveBed);
    f.in.pointer.x+=s;
    f.normal.anchor.x+=4*s;
    f.tick();
    REQUIRE(!f.a[0].event && f.a[0].driven);
    f.play(2.2);
    REQUIRE(!f.a[0].driven && f.a[0].move==SCLiveFollow);
    f.in.flags=SCLivePerches;
    f.in.windowCount=1;
    bool reached=false;
    for (int i=0;i<60*19;++i) {
        f.tick();
        if (f.a[0].ledge) {reached=true;break;}
    }
    REQUIRE(reached);
    f.in.pointer=f.normal.anchor;
    f.tick();
    REQUIRE(!f.a[0].ledge && f.a[0].driven);
    f.play(2.);
    REQUIRE(!f.a[0].driven);
    f.in.petCount=2;
    f.in.flags=0;
    f.force(SCLiveCuddle);
    f.play(1.);
    REQUIRE(f.a[0].partner==1);
    f.in.petCount=1;
    f.tick();
    REQUIRE(!f.a[0].event && f.a[0].partner<0 && !f.a[1].visible);
    f.play(3.);
    f.in.itemCount=0;
    for (int invalid:std::array<int,8>{SCLiveBed,SCLiveKnock,SCLiveJump,SCLiveDizzy,SCLiveSteal,SCLiveCompete,-400,999}) {
        f.force(invalid);
        f.tick();
        REQUIRE(!f.a[0].driven);
    }
    f.in.flags=SCLiveAutoEvents|SCLiveReduced;
    f.in.itemCount=1;
    f.play(.2);
    f.force(SCLiveBed);
    f.play(2.45);
    REQUIRE(f.a[0].event==SCLiveBed);
    f.items[0].key=0;
    f.tick();
    REQUIRE(!f.a[0].event && !f.o[0].visible);
    f.in.flags=0;
    f.play(3.);
    REQUIRE(!f.a[0].driven);
}

void openings() {
    int startled=0;
    for (int seed=1;seed<80;++seed) {
        Scene f(94,30,seed);
        f.in.primary=nullptr;
        f.in.petCount=1;
        f.in.windowCount=0;
        f.in.flags=SCLiveAutoEvents|SCLivePerches;
        f.pets[0].personality=SCLiveShy;
        f.play(.22);
        REQUIRE(f.a[0].visible && !f.a[0].event);
        f.in.windowCount=1;
        f.tick();
        startled+=f.a[0].event==SCLiveStartle;
        f.play(1.3);
        REQUIRE(!f.a[0].event);
    }
    REQUIRE(startled>=38 && startled<79);
}

void safety() {
    sc_living_free(nullptr);
    sc_living_reset(nullptr);
    sc_living_force(nullptr,SCLiveCuddle,-1,-1,0);
    REQUIRE(sc_living_step(nullptr,nullptr,nullptr,nullptr)>.1);
    Scene f;
    f.tick();
    f.in.windowCount=670;
    f.in.petCount=4000;
    f.in.itemCount=300;
    f.tick();
    REQUIRE(!f.a[0].visible && !f.o[0].visible);
    f.in.petCount=3;
    f.in.itemCount=10;
    f.in.windows=nullptr;
    f.pets[1].key=f.pets[0].key;
    f.items[0].kind=-2;
    f.items[3].size=std::numeric_limits<double>::infinity();
    f.items[2].anchor.y=std::numeric_limits<double>::quiet_NaN();
    f.pets[2].species=-1;
    f.tick();
    REQUIRE(f.a[0].visible && !f.a[1].visible && !f.a[2].visible);
    REQUIRE(!f.o[0].visible && !f.o[2].visible && !f.o[3].visible && f.o[1].visible);
    f.in.screenCount=0;
    f.tick();
    REQUIRE(!f.a[0].visible && !f.o[1].visible);
    f.in.screenCount=1;
    f.in.now=std::numeric_limits<double>::quiet_NaN();
    f.tick();
    REQUIRE(!f.a[0].visible && !f.o[1].visible);
    f.in.now=-100000;
    f.tick();
    REQUIRE(f.a[0].visible && f.o[1].visible);
}


void edges(double s) {
    Scene f(s);
    f.in.flags=SCLivePerches;
    f.in.petCount=1;
    f.in.itemCount=7;
    f.play(.25);
    f.force(SCLiveBed,0,-1,27);
    f.play(.23);
    REQUIRE(f.a[0].event==SCLiveJump && f.a[0].lead);
    f.in.windowCount=0;
    f.tick();
    REQUIRE(f.a[0].event==SCLiveFall && f.o[6].falling);
    f.play(3.);
    f.items[6].key=37;
    f.in.windowCount=1;
    f.force(SCLiveBed,0,-1,37);
    f.play(1.6);
    REQUIRE(f.a[0].event==SCLiveBed && f.o[6].actor==0 && f.a[0].ledge==700);
    double separation=f.a[0].anchor.x-f.o[6].anchor.x;
    for (int i=0;i<60;++i) {
        f.windows[0].box.left+=.016*s;
        f.windows[0].box.top+=.01*s;
        f.tick();
        REQUIRE(near(f.a[0].anchor.x-f.o[6].anchor.x,separation));
        REQUIRE(f.a[0].anchor.y<=f.o[6].anchor.y+.0001*s);
    }
    f.in.windowCount=0;
    f.tick();
    REQUIRE(f.a[0].event==SCLiveFall && f.o[6].falling);
    f.normal.anchor={6.98*s,-3.96*s};
    auto prev=f.a[0].anchor;
    bool settled=false;
    for (int j=0;j<350;++j) {
        f.tick();
        REQUIRE(distance(prev,f.a[0].anchor)<s*.2);
        prev=f.a[0].anchor;
        if (!f.a[0].driven) {settled=true;break;}
    }
    REQUIRE(settled);
    f.in.windowCount=1;
    f.force(SCLiveJump);
    f.tick();
    REQUIRE(distance(prev,f.a[0].anchor)<s*.02 && f.a[0].event==SCLiveJump);
    f.play(2.);
    REQUIRE(f.a[0].ledge==700);
    bool fell=false;
    for (int j=0;j<370;++j) {
        f.tick();
        if (f.a[0].event==SCLiveFall && f.a[0].anchor.y>f.windows[0].box.top+.25*s) {fell=true;break;}
    }
    REQUIRE(fell);
}

void preferences() {
    Scene f;
    f.in.petCount=1;
    f.in.primary=nullptr;
    f.in.itemCount=1;
    f.in.flags=SCLiveAutoEvents|SCLiveReduced;
    f.items[0].kind=SCLiveTunnelItem;
    for (int k=0;k<60*35;++k) {
        f.tick();
        REQUIRE(!f.a[0].event && f.a[0].move!=SCLiveRun);
    }
    f.items[0].kind=SCLivePostItem;
    bool used=false;
    for (int k=0;k<60*20;++k) {
        f.tick();
        if (f.a[0].event==SCLiveScratch) {used=true;break;}
    }
    REQUIRE(used);
    f.in.flags=0;
    f.tick();
    REQUIRE(!f.a[0].event);
    f.in.petCount=2;
    f.force(SCLiveGroom,1,0);
    f.play(3.);
    REQUIRE(f.a[1].lead && f.a[1].event==SCLiveGroom && !f.a[0].lead && f.a[1].clip==SCGroom);
    f.in.flags=SCLiveInteract;
    f.in.button=4;
    f.in.pointer=f.a[0].anchor;
    f.in.pressed=4;
    f.tick();
    REQUIRE(f.a[0].event==SCLivePet && !f.a[1].event && f.a[1].partner<0);
    f.in.flags=0;
    f.play(2.);
    f.force(SCLiveCompete,1,0);
    f.play(2.2);
    REQUIRE(f.a[0].event==SCLiveCompete && f.a[1].event==SCLiveCompete);
    f.in.pointer.x+=f.s;
    f.play(.65);
    REQUIRE(std::abs(.5*(f.a[0].anchor.x+f.a[1].anchor.x)-f.in.pointer.x)<.04*f.s);
    f.in.pointer.x=17*f.s;
    f.tick();
    REQUIRE(!f.a[0].event && !f.a[1].event);
    f.in.flags=SCLiveInteract;
    f.in.button=3; // ambiguous two-button binding is ignored
    f.in.pointer=f.a[0].anchor;
    f.in.held=f.in.pressed=3;
    f.play(.44);
    REQUIRE(!f.a[0].event);
}

void reconfigure() {
    Scene f;
    uint32_t bits=5181;
    auto draw=[&](unsigned n) {
        bits=bits*1664525u+1013904223u;
        return (bits>>4)%n;
    };
    f.in.itemCount=12;
    f.in.screenCount=2;
    f.in.flags=SCLiveInteract|SCLiveAutoEvents|SCLivePerches|SCLivePointerPlay;
    f.in.button=4;
    int species=0;
    for (int k=0;k<40000;++k) {
        if (!draw(7)) f.in.pointer={double(draw(2300))-700.,double(draw(1100))-400.};
        if (!draw(319)) f.in.petCount=1+draw(3);
        if (!draw(271)) f.in.itemCount=draw(13);
        if (!draw(87)) f.in.windowCount=draw(2);
        if (!draw(421)) f.in.screenCount=draw(3);
        if (!draw(72)) f.windows[0].box.top=double(draw(700))-250.;
        if (!draw(100)) f.pets[draw(3)].personality=int(draw(7));
        if (!draw(689)) f.pets[1].species=species++%SCSpeciesCount;
        if (!draw(137)) f.pets[draw(3)].size=24.+draw(290);
        if (!draw(85)) f.force(1+draw(SCLiveEventCount-1),draw(3));
        if (!draw(47)) {f.in.held=f.in.pressed=4; f.in.pointer=f.a[draw(3)].anchor;}
        if (!draw(21)) f.in.held=0;
        if (!draw(69)) f.normal.anchor={double(draw(1900))-660.,double(draw(750))-230.};
        f.in.paused=!draw(613);
        f.h=1./(20+draw(180));
        f.tick();
    }
}

void routines() {
    // A fixed seed makes the preference comparison meaningful. All beds are
    // interchangeable except their IDs. Put the second one first on alternate
    // runs and move it, so a stored index or location cannot pass this check.
    auto firstChoice=[](int seed,int routine,int hour,uintptr_t favorite,
                        bool validPet,int count,bool reduced) {
        Scene f(70,30,seed);
        f.in.primary=nullptr;
        f.in.petCount=count;
        f.in.itemCount=2;
        f.items[0].kind=f.items[1].kind=SCLiveBedItem;
        if (seed&1) std::swap(f.items[0],f.items[1]);
        f.items[0].anchor={-180.,190.};
        f.items[1].anchor={180.,190.};
        f.in.flags=SCLiveAutoEvents|(reduced?SCLiveReduced:0);
        for (int i=0;i<count;++i) {
            sc_living_habit(f.world,i,validPet?f.pets[i].key:99999,favorite,routine,hour);
        }
        for (int frame=0;frame<420;++frame) {
            f.tick();
            for (auto &actor:f.a) if (actor.event!=SCLiveNone) {
                if (reduced) REQUIRE(actor.event!=SCLiveTag && actor.event!=SCLiveChase &&
                                     actor.event!=SCLiveZoomies && actor.event!=SCLiveWrestle);
                return std::make_pair(actor.event,actor.prop);
            }
        }
        return std::make_pair(0,uintptr_t(0));
    };
    auto pairEventTest=[](int e) {
        return (e>=SCLiveChase && e<=SCLiveSleepTogether) || e==SCLiveTag || e==SCLiveHighFive || e==SCLiveLeapfrog || e==SCLiveBoop || e==SCLiveDuet;
    };
    int favorite=0,regular=0,night=0,day=0,social=0,solo=0;
    constexpr int trials=192;
    for (int i=0;i<trials;++i) {
        const auto plain=firstChoice(i,SCLiveClassic,9,0,true,1,false);
        regular+=plain.second==22;
        REQUIRE(plain==firstChoice(i,SCLivePlayful,12,22,false,1,false));
        REQUIRE(plain==firstChoice(i,222,-1,88888,true,1,false));
        favorite+=firstChoice(i,SCLiveClassic,9,22,true,1,false).second==22;
        night+=firstChoice(i,SCLiveAdaptive,23,0,true,2,false).first==SCLiveBed;
        day+=firstChoice(i,SCLiveAdaptive,13,0,true,2,false).first==SCLiveTag;
        social+=pairEventTest(firstChoice(i,SCLiveSocial,22,0,true,2,false).first);
        solo+=firstChoice(i,SCLivePlayful,16,0,true,1,false).first==SCLiveZoomies;
        firstChoice(i,SCLivePlayful,14,0,true,2,true);
        firstChoice(i,SCLiveSocial,19,0,true,2,true);
    }
    REQUIRE(favorite>regular+trials/8 && night>trials/4 && day>trials/4);
    REQUIRE(social>trials/2 && solo>trials/3);
    std::printf("Habits · %d solo choices, second bed %d -> %d, night beds %d, day tags %d, social %d, solo sprints %d\n",
                trials,regular,favorite,night,day,social,solo);
    Scene f;
    f.in.primary=nullptr;
    f.in.itemCount=2;
    f.items[0].kind=f.items[1].kind=SCLiveBedItem;
    f.in.petCount=2;
    for (int slot=0;slot<2;++slot)
        sc_living_habit(f.world,slot,f.pets[slot].key,22,SCLivePlayful,15);
    sc_living_habit(nullptr,0,10,22,SCLiveAdaptive,0);
    sc_living_habit(f.world,-1,10,22,SCLiveAdaptive,0);
    sc_living_habit(f.world,SCLivePetLimit,10,22,SCLiveAdaptive,0);
    f.play(12);
    for (auto &actor:f.a) REQUIRE(!actor.event);
    f.force(SCLiveBed,0,-1,22);
    f.tick();
    f.force(SCLiveBed,1,-1,22);
    f.tick();
    REQUIRE(f.a[0].prop==22 && f.a[1].prop!=22);
    f.force(SCLiveBed,1,-1,21);
    f.tick();
    REQUIRE(f.a[0].prop==22 && f.a[1].prop==21);
    f.in.itemCount=1;
    f.tick();
    REQUIRE(!f.a[0].prop && f.a[1].prop==21);
    f.force(SCLiveTag,0,1);
    bool bounce[2]{};
    double peak=0,low=0,first=0;
    bool measured=false;
    for (int k=0;k<600;++k) {
        f.tick();
        auto &a=f.a[0], &b=f.a[1];
        if (a.event!=SCLiveTag) continue;
        REQUIRE(b.event==a.event && b.partner==0 && a.partner==1);
        REQUIRE(a.lead && !b.lead && near(a.eventPhase,b.eventPhase));
        const double middle=(a.anchor.x+b.anchor.x)*.5;
        if (!measured) {first=middle; measured=true;}
        peak=std::max(peak,(middle-first)*a.side);
        low=std::min(low,(middle-first)*a.side);
        REQUIRE((b.anchor.x-a.anchor.x)*a.side>f.s*.72);
        if (a.eventPhase<.5) bounce[0]|=b.lift>f.s*.06 && !a.lift;
        else bounce[1]|=a.lift>f.s*.06 && !b.lift;
    }
    REQUIRE(peak>f.s && low<-f.s && bounce[0] && bounce[1]);
}

void stress() {
    constexpr int n=120000;
    Scene f,g;
    for (auto *host:{&f,&g}) {
        auto &w=*host;
        w.in.flags=SCLivePerches|SCLiveAutoEvents|SCLivePointerPlay|SCLiveInteract;
        w.in.button=1;
        w.in.screenCount=8;
        for (int j=0;j<8;++j) w.displays[j]={(-7+j*14.)*w.s,-4*w.s,14*w.s,10*w.s};
        w.in.itemCount=12;
        w.in.windowCount=64;
        for (int j=1;j<64;++j)
            w.windows[j]={uintptr_t(700+j),{(-4.+(j/8)*14.)*w.s,(-2.+j%8*.85)*w.s,8*w.s,2*w.s},1};
        w.pets[2].size*=.67;
        w.pets[1].size*=1.32;
    }
    double travel=0;
    std::array<bool,SCLiveEventCount> happened{};
    auto move=[&](Scene &h,int k) {
        if (!(k%800)) {
            h.pets[1].species=(k/800)%SCSpeciesCount;
            h.pets[2].personality=k/800%7;
            h.in.pointer={h.s*std::sin(k*.65),h.s*std::cos(k*.75)};
        }
        h.tick();
    };
    for (int k=0;k<n;++k) {
        move(f,k);
        if (k==0) sc_living_reset(g.world);
        move(g,k);
        for (int i=0;i<3;++i) {
            auto &b=f.a[i], &c=g.a[i];
            REQUIRE(b.visible==c.visible && b.event==c.event && b.clip==c.clip);
            REQUIRE(near(b.yaw,c.yaw) && near(b.phase,c.phase) && near(b.eventPhase,c.eventPhase));
            REQUIRE(b.partner==c.partner && near(b.anchor.x,c.anchor.x) && near(b.anchor.y,c.anchor.y));
            if (b.visible) {
                travel+=std::hypot(b.velocity.x,b.velocity.y)*f.h/f.s;
                happened[b.event]=true;
            }
        }
    }
    int unique=int(std::count(happened.begin()+1,happened.end(),true));
    REQUIRE(unique>=12 && travel>100.);
    auto start=std::chrono::steady_clock::now();
    for (int k=0;k<n;++k) {
        f.in.now+=f.h;
        sc_living_step(f.world,&f.in,f.a,f.o);
    }
    double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/n;
    std::printf("Living stress · %d automatic events · %.3f us/step at 3 actors, 12 items, 8 displays, 64 windows\n",unique,us);
}
}
// Feed only a pointer stream. An explicit demo must not be needed.
static void handsFree(double scale,int rate) {
    for (int mode:{0,1,2,3,4,5,6,7,8,9,10}) {
        Scene f(scale,rate);
        f.in.flags=mode==2?0:SCLivePointerPlay;
        if (mode==3) f.in.flags|=SCLiveReduced;
        f.in.petCount=1;
        f.in.itemCount=0;
        f.normal.clip=SCWalk;
        if (mode==4) f.in.held=1;
        if (mode==5) f.normal.clip=SCSleep;
        const double unit=std::clamp(scale,42.,130.);
        bool seen=false;
        int found=0;
        for (int i=0;i<=rate;++i) {
            const double phase=double(i)/rate,angle=phase*6.28318530718;
            const double r=.66*unit;
            f.in.pointer={r*std::cos(angle),r*std::sin(angle)*(mode==10 ? -1.:1.)};
            if (mode==0) f.in.pointer={r*std::cos(2.5*angle),r*.045*std::sin(angle)};
            if (mode==6) f.in.pointer={r*(2*phase-1),0.};
            if (mode==7) f.in.pointer={r*std::cos(angle)*.14,r*std::sin(angle)*.12};
            if (mode==8 && i==rate/2) f.in.paused=1;
            else f.in.paused=0;
            if (mode==9 && i==rate/2) f.in.pressed=1;
            f.tick();
            if (f.a[0].event) { seen=true;found=f.a[0].event; }
        }
        if (mode==0 || mode==1 || mode==10) {
            REQUIRE(seen && found==(mode==0?SCLivePounce:SCLiveOrbit));
            if (mode==0) f.in.flags=0;
            if (mode==1) f.in.held=1;
            if (mode==10) f.in.flags|=SCLiveReduced;
            f.tick();REQUIRE(!f.a[0].event);
        } else REQUIRE(!seen);
    }
    for (int e:{SCLiveLedgePeek,SCLiveBalance}) {
        Scene f(scale,rate);
        f.in.petCount=1;
        f.in.flags=SCLivePerches;
        f.tick();
        f.force(e);
        bool performed=false;
        for (int k=0;k<rate*4;++k) {
            f.tick();
            auto &a=f.a[0];
            if (a.event!=e) continue;
            REQUIRE(a.ledge==700);
            REQUIRE(near(a.anchor.y,f.windows[0].box.top));
            f.windows[0].box.top+=.16*scale/rate;
            f.windows[0].box.left+=.22*scale/rate;
            if (a.eventPhase>.41) {performed=true;break;}
        }
        REQUIRE(performed);
        f.in.windowCount=0;
        f.tick();
        REQUIRE(f.a[0].event==SCLiveFall && !f.a[0].ledge);
    }
}

int main() {
    for (double s:{20.,44.,94.,132.,264.}) {
        for (int hz:{30,60,120,144}) performances(s,hz);
        for (int hz:{24,60,144}) handsFree(s,hz);
        ledges(s);
        crossings(s);
        behavior(s);
        edges(s);
        for (unsigned button:{1,2,4,8,16}) picking(s,button);
    }
    safety();
    openings();
    preferences();
    reconfigure();
    routines();
    stress();
    std::printf("Living PASS · %zu checks and %zu scene frames\n",checks,frames);
}
