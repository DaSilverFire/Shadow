// Run from the repo root. No desktop, renderer or assets required.
// c++ -std=c++17 -O2 -I Sources/ShadowCore/include Sources/ShadowCore/Living.cpp Sources/ShadowCore/Atlas.cpp Art/Checks/WindowPlay.cpp -o /tmp/window-play
#include "Living.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
size_t checks=0, frames=0;
int event=0, side=0, hz=0, variant=0;
double scale=0, clockTime=0;
#define CHECK(test) do { ++checks; if (!(test)) { \
    std::fprintf(stderr,"WindowPlay failed at line %d (event %d, side %d, %.1f pt, %d Hz, case %d, t %.5f): %s\n", \
        __LINE__,event,side,scale,hz,variant,clockTime,#test); std::exit(1); } } while(0)

constexpr uintptr_t key=314;
double distance(SCPoint a,SCPoint b) {return std::hypot(a.x-b.x,a.y-b.y);}
bool near(double a,double b) {return std::abs(a-b)<1.e-6;}
bool contains(SCDisplay d,SCPoint p) {
    return p.x>=d.left && p.y>=d.top && p.x<d.left+d.width && p.y<d.top+d.height;
}
bool social(int e) {return e==SCLiveBoop || e==SCLiveDuet;}
bool wall(int e) {return e==SCLiveClimb || e==SCLiveSlide;}

struct Scene {
    SCLivingWorld *world;
    SCDisplay screens[2]{};
    SCRoamSurface windows[2]{};
    SCLivingPet pets[3]{};
    SCLivingInput input{};
    SCLivingActor actors[3]{};
    SCLivingProp props[12]{};
    const double s,dt;
    const int dir,rate;
    // The far side is deliberately too close to the screen edge. Coordinates
    // include negative desktop space so left and right are genuinely distinct.
    Scene(double size,int rate,int direction,uint64_t seed=705) :
        world(sc_living_new(seed)),s(size),dt(1./rate),dir(direction),rate(rate) {
        hz=rate; side=dir; scale=s;
        CHECK(world);
        screens[0]={-8*s,-4*s,16*s,10*s};
        screens[1]={8*s,-2*s,16*s,10*s};
        windows[0]={key,{dir<0?-3*s:-7.7*s,0,10.7*s,2.6*s},1};
        pets[0]={17,{dir*5.2*s,4.4*s},s,SCSpeciesCat,SCLiveAffectionate};
        pets[1]={18,{-dir*1.8*s,3.9*s},s,SCSpeciesDog,SCLiveAffectionate};
        input.screens=screens; input.screenCount=1;
        input.windows=windows; input.windowCount=1;
        input.pets=pets; input.petCount=1;
        input.flags=SCLivePerches;
    }
    Scene(const Scene &)=delete;
    ~Scene() {sc_living_free(world);}
    void start(int e,int slot=0,int partner=-1) {
        event=e;
        sc_living_force(world,e,slot,partner,0);
    }
    void tick() {
        ++frames;
        scale=s;
        clockTime=input.now+=dt;
        double next=sc_living_step(world,&input,actors,props);
        CHECK(next>0 && next<=.25);
        for (int i=0;i<3;++i) {
            const auto &a=actors[i];
            if (!a.visible) continue;
            CHECK(!input.paused && i<input.petCount && a.size==pets[i].size);
            CHECK(std::any_of(screens,screens+input.screenCount,[&](SCDisplay d){return contains(d,a.anchor);}));
            CHECK(near(a.anchor.y,a.ground.y-a.lift) && a.lift>=0);
            CHECK(a.event>=SCLiveNone && a.event<SCLiveEventCount);
            CHECK(a.eventPhase>=0 && a.eventPhase<=1 && std::isfinite(a.yaw));
            CHECK(std::isfinite(a.velocity.x) && std::isfinite(a.velocity.y));
            if (a.partner>=0) {
                CHECK(a.partner!=i && a.partner<3);
                const auto &b=actors[a.partner];
                CHECK(b.visible && b.event==a.event && b.partner==i && a.lead!=b.lead);
                CHECK(near(a.eventPhase,b.eventPhase) && near(a.side,-b.side));
            }
        }
    }
    void warm() {for (int i=0;i<rate/3;++i) tick();}
    double outside() const {
        auto r=windows[0].box;
        return dir*(actors[0].anchor.x-r.left-(dir>0?r.width:0.))/s;
    }
    double depth() const {return (actors[0].anchor.y-windows[0].box.top)/s;}
    void move(double t) {
        auto &r=windows[0].box;
        r.left=(dir<0?-3.:-7.7)*s+.18*s*std::sin(2.1*t);
        r.top=.22*s*std::sin(1.7*t);
    }
};

// Compare the same physical path with every desktop coordinate doubled.
// Measure the wall segment in the window's frame, not in screen space.
void traverse(int e,double size,int rate,int direction,double height,bool moving) {
    variant=moving;
    Scene f(size,rate,direction), twice(2*size,rate,direction);
    f.windows[0].box.height=height*f.s;
    twice.windows[0].box.height=height*twice.s;
    f.warm(); twice.warm();
    f.start(e); twice.start(e);
    const bool up=e==SCLiveClimb;
    const double duration=up?3.4:3.25;
    int active=0, contacts=0;
    double first=0,last=0,phase=0,maxLift=0;
    std::array<double,4> pulls{};
    bool walked=false,leapt=false;
    auto prev=f.actors[0].anchor;
    for (int k=0;k<rate*10;++k) {
        if (moving && active) {
            f.move(active*f.dt); twice.move(active*f.dt);
            // Reduced motion must leave requested demonstrations available.
            if (phase>.35) twice.input.flags|=SCLiveReduced;
        }
        f.tick(); twice.tick();
        const auto &a=f.actors[0], &b=twice.actors[0];
        CHECK(a.visible && b.visible && a.event==b.event && a.ledge==b.ledge);
        CHECK(near(a.anchor.x*2,b.anchor.x) && near(a.anchor.y*2,b.anchor.y));
        CHECK(near(a.eventPhase,b.eventPhase) && near(a.yaw,b.yaw));
        CHECK(distance(prev,a.anchor)<16*size*f.dt);
        prev=a.anchor;
        if (!active) {
            walked|=a.move==SCLiveWalk || a.move==SCLiveRun;
            leapt|=a.event==SCLiveJump && a.lift>.1*size;
        }
        if (a.event!=e) {
            if (active) break;
            continue;
        }
        CHECK(a.driven && a.lead && a.partner==-1 && a.ledge==key);
        CHECK(a.side==-direction);
        CHECK(a.eventPhase>phase && a.eventPhase-phase<=f.dt/duration+1.e-6);
        phase=a.eventPhase;
        maxLift=std::max(maxLift,a.lift/f.s);
        if (phase>.43 && phase<.70) CHECK(a.yaw*a.side>1.2);
        // Turn away from the wall on landing, before handing the pose back.
        if (!up && phase>.85) CHECK(a.yaw*a.side<.56);
        if (up && phase>=.16 && phase<.76) {
            const int pull=std::min(3,int((phase-.16)/.15));
            CHECK(near(f.outside(),.42));
            pulls[pull]=f.depth();
        }
        ++active;
        if (std::abs(f.outside()-.42)<.02 && f.depth()>.05) {
            if (!contacts) first=f.depth();
            else CHECK((f.depth()-last)*(up?-1.:1.)>=-.03);
            last=f.depth();
            ++contacts;
        }
    }
    CHECK(phase>.97 && std::abs(active*f.dt-duration)<2*f.dt);
    CHECK(contacts>rate/3 && (last-first)*(up?-1.:1.)>.90*(std::min(height,3.2)-.45));
    CHECK(std::max(first,last)<=3.25);
    const auto &a=f.actors[0];
    if (up) {
        CHECK(walked && a.ledge==key && near(f.depth(),0) && near(f.outside(),-.43));
        CHECK(maxLift>.28 && maxLift<=.290001);
        const double heightUsed=std::min(height,3.2);
        double beforePull=heightUsed;
        for (double p:pulls) {
            CHECK(std::abs((beforePull-p)/(heightUsed-.45)-.25)<.008);
            beforePull=p;
        }
        const auto before=a.anchor;
        f.windows[0].box.left+=.08*size;
        f.windows[0].box.top-=.04*size;
        f.tick();
        CHECK(a.ledge==key && near(a.anchor.x,before.x+.08*size) && near(a.anchor.y,before.y-.04*size));
    } else {
        CHECK(maxLift>.13 && maxLift<=.140001);
        CHECK(leapt && !a.ledge && near(f.outside(),.42) && near(f.depth(),std::min(height,3.2)));
    }
}

// A rejected demonstration must leave the follower undisturbed, including
// the approach phase before the event would have been exposed to the host.
void unavailable(int e,int direction) {
    for (int k=0;k<13;++k) {
        variant=k;
        Scene f(82,60,direction);
        auto &w=f.windows[0];
        auto &r=w.box;
        const auto screen=f.screens[0];
        switch (k) {
            case 0: f.input.flags=0; break;
            case 1: w.perch=0; break;
            case 2: w.key=0; break;
            case 3: r.height=.69*f.s; break;
            case 4: r.top=screen.top+screen.height-.89*f.s; break;
            case 5: r.top=screen.top+1.10*f.s; break;
            case 6: r.left=-7*f.s; r.width=14*f.s; break;
            case 7: r=screen; break;
            case 8: f.input.windowCount=0; break;
            case 9: f.input.screenCount=2; r.left+=16*f.s; break;
            case 10: // A higher, non-perchable window hides the top.
            case 11: // Only the middle of the wall is obstructed.
                f.windows[1]=w;
                w={55,{-8*f.s,(k==10?-.35:1.)*f.s,16*f.s,.2*f.s},0};
                f.input.windowCount=2;
                break;
            case 12: r.width=.7*f.s; break;
        }
        SCOutput normal{};
        normal.anchor=f.pets[0].anchor; normal.opacity=1;
        f.input.primary=&normal;
        f.warm();
        f.start(e);
        for (int i=0;i<90;++i) {
            f.tick();
            const auto &a=f.actors[0];
            CHECK(a.visible && !a.driven && !a.event && !a.ledge);
            CHECK(distance(a.anchor,normal.anchor)<1.e-6);
        }
    }
}

// Straddle the monitor seam. The pointer follower must use only its own
// display and return to its ordinary tracking state after both performances.
void follower(int e,int direction) {
    for (int k=0;k<3;++k) {
        variant=k;
        Scene f(92,60,direction);
        f.screens[1]={-direction*16.*f.s-8*f.s,-2*f.s,16*f.s,10*f.s};
        f.input.screenCount=2;
        f.windows[0].box={direction<0?-3*f.s:-13*f.s,0,16*f.s,2.6*f.s};
        SCOutput normal{};
        normal.anchor=f.pets[0].anchor; normal.opacity=1;
        f.input.primary=&normal;
        f.warm(); f.start(e);
        const auto &a=f.actors[0];
        for (int j=0;j<480;++j) {
            f.tick();
            CHECK(a.visible && a.driven && contains(f.screens[0],a.anchor));
            if (k==0 && (e==SCLiveClimb ? a.move==SCLiveRun : a.lift>.12*f.s)) break;
            if (a.event==e && a.eventPhase>(k==1?.45:.98)) break;
        }
        if (k==0) {
            // Unavailable during the approach. A walking actor can simply
            // turn around, but the airborne actor needs a landing.
            CHECK(!a.ledge && a.event!=e);
            f.input.windowCount=0;
            f.tick();
            CHECK(!a.ledge && a.event==(e==SCLiveClimb?SCLiveNone:SCLiveFall));
        } else if (k==1) {
            CHECK(a.ledge==key && a.event==e);
            f.input.paused=1; f.tick();
            CHECK(!a.visible);
            f.input.paused=0; f.tick();
            CHECK(a.visible && !a.driven && !a.event && !a.ledge);
        } else {
            CHECK(a.ledge==key && a.event==e);
            for (int j=0;j<10;++j) f.tick();
            CHECK(!a.event && a.ledge==(e==SCLiveClimb?key:0));
            f.input.pointer.x+=f.s;
        }
        f.input.flags=0;
        for (int j=0;j<180;++j) f.tick();
        CHECK(a.visible && !a.driven && !a.event && !a.ledge && near(distance(a.anchor,normal.anchor),0));
    }
}

void interrupt(int e,int direction) {
    for (int k=0;k<10;++k) {
        variant=k;
        Scene f(86,60,direction);
        f.input.screenCount=2;
        f.warm(); f.start(e);
        auto &a=f.actors[0];
        for (int j=0;j<480;++j) {
            if (a.event==e) f.move(a.eventPhase*3.);
            f.tick();
            if (a.event==e && f.depth()>.85 && f.depth()<1.6 && std::abs(f.outside()-.42)<.02) break;
        }
        CHECK(a.event==e && a.ledge==key && f.depth()>.85 && f.depth()<1.6);
        auto previous=a;
        switch (k) {
            case 0: f.input.windowCount=0; break;
            case 1: f.windows[0].perch=0; break;
            case 2: f.windows[0].key+=1; break;
            case 3: f.input.flags=0; break;
            case 4: f.windows[0].box.left+=16*f.s; break;
            case 5:
                f.windows[1]=f.windows[0];
                f.windows[0]={71,{a.anchor.x-.3*f.s,a.anchor.y-.5*f.s,.6*f.s,.45*f.s},0};
                f.input.windowCount=2;
                break;
            case 6: // A window behind the active one cannot occlude it.
                f.windows[1]={71,f.screens[0],0};
                f.input.windowCount=2;
                f.tick();
                CHECK(a.event==e && a.ledge==key && a.eventPhase>previous.eventPhase);
                continue;
            case 7: // Fullscreen protection is expressed by removing this monitor.
                f.screens[0]=f.screens[1]; f.input.screenCount=1;
                f.tick();
                CHECK(!a.visible);
                f.tick();
                CHECK(a.visible && contains(f.screens[0],a.anchor) && !a.event && !a.ledge);
                continue;
            case 8:
            case 9:
                f.input.paused=1;
                f.tick();
                CHECK(!a.visible && !a.event && !a.ledge);
                f.start(e);
                f.input.now+=3600;
                f.tick();
                CHECK(!a.visible);
                f.input.paused=0;
                if (k==8) {
                    f.tick();
                    CHECK(a.event==e && a.ledge==key && near(a.eventPhase,previous.eventPhase));
                    CHECK(distance(previous.anchor,a.anchor)<1.e-6);
                    continue;
                }
                f.input.windowCount=0;
                break;
        }
        f.tick();
        CHECK(a.visible && a.event==SCLiveFall && !a.ledge);
        CHECK(distance(previous.anchor,a.anchor)<.2*f.s);
        for (int j=0;j<120;++j) {
            f.tick();
            CHECK(a.visible && !a.ledge && !wall(a.event));
        }
        CHECK(!a.event && a.anchor.y>previous.anchor.y+f.s);
    }
}

// A resize along the bottom edge changes the usable length but does not
// move the top corner. Compare growth with a second, unmodified window.
void resize(int e,int direction) {
    for (int k=0;k<3;++k) {
        variant=k;
        Scene f(100,60,direction),control(100,60,direction);
        const double height=k==1 ? 1.55:3.2;
        f.windows[0].box.height=control.windows[0].box.height=height*f.s;
        f.warm(); control.warm();
        f.start(e); control.start(e);
        auto &a=f.actors[0];
        const double phase=e==SCLiveClimb ? (k==0?.15:k==1?.2:.58) : (k==2?.38:.84);
        for (int i=0;i<480;++i) {
            f.tick(); control.tick();
            if (a.event==e && a.eventPhase>phase) break;
        }
        CHECK(a.event==e && a.ledge==key);
        f.windows[0].box.height=(k==0?.8:k==1?2*height:2.25)*f.s;
        for (int i=0;i<240;++i) {
            const auto before=a.anchor;
            f.tick(); control.tick();
            CHECK(a.visible && distance(before,a.anchor)<.2*f.s);
            if (k==0) {
                CHECK(a.event==SCLiveFall && !a.ledge);
                break;
            }
            if (k==1) CHECK(distance(a.anchor,control.actors[0].anchor)<1.e-6);
            if (a.event!=e) break;
            CHECK(a.ledge==key && f.depth()<=f.windows[0].box.height/f.s+.001);
        }
        if (k!=0) CHECK(!a.event && a.ledge==(e==SCLiveClimb?key:0));
    }
}

void pair(int e,int direction,int rate,int lead,double ratio) {
    variant=lead;
    Scene f(83,rate,direction);
    f.input.flags=lead?SCLiveReduced:0; // Explicit requests remain available with spontaneous events off.
    f.input.petCount=2;
    f.pets[1].size*=ratio;
    f.warm();
    f.start(e,lead,lead?0:-1);
    const auto &a=f.actors[lead], &b=f.actors[1-lead];
    double phase=0,nearest=100,furthest=0;
    std::array<double,4> peak{};
    int touches=0,beats=0;
    const double mean=.5*(a.size+b.size);
    SCPoint startA{},startB{};
    double travelA=0,travelB=0;
    for (int j=0;j<rate*14;++j) {
        auto prevA=a.anchor,prevB=b.anchor;
        f.tick();
        CHECK(distance(prevA,a.anchor)<16*f.dt*a.size && distance(prevB,b.anchor)<16*f.dt*b.size);
        if (a.event!=e) {
            if (phase>0) break;
            continue;
        }
        CHECK(a.lead && a.partner==1-lead && b.partner==lead);
        CHECK(a.driven && b.driven && a.eventPhase>phase);
        if (!phase) {startA=a.anchor; startB=b.anchor;}
        phase=a.eventPhase;
        double gap=distance(a.anchor,b.anchor)/mean;
        nearest=std::min(nearest,gap);
        furthest=std::max(furthest,gap);
        travelA=std::max(travelA,distance(startA,a.anchor)/a.size);
        travelB=std::max(travelB,distance(startB,b.anchor)/b.size);
        if (e==SCLiveBoop && phase>=.45 && phase<=.47) {
            ++touches;
            CHECK(near(std::abs(a.anchor.x-b.anchor.x),mean));
            CHECK(near(a.anchor.y-.34*a.size,b.anchor.y-.34*b.size));
        }
        if (e==SCLiveDuet) {
            CHECK(near(a.lift/a.size,b.lift/b.size));
            CHECK(a.lift/a.size<=.198001);
            if (a.lift>0 && near(prevA.y,startA.y)) ++beats;
            for (int k=0;k<4;++k) if (std::abs(phase-(.22+.20*k))<.008) {
                double sign=(k%2?1.:-1.);
                CHECK((a.anchor.x-startA.x)*a.side*sign>.095*a.size);
                CHECK((b.anchor.x-startB.x)*b.side*sign>.095*b.size);
                peak[k]=std::max(peak[k],a.lift/a.size);
            }
        }
    }
    CHECK(phase>.97 && !a.event && !b.event && a.partner==-1 && b.partner==-1);
    CHECK(travelA>.025 && travelB>.025 && nearest>.39);
    if (e==SCLiveBoop) CHECK(touches && furthest-nearest>.38);
    else {
        CHECK(beats==4);
        for (double value:peak) CHECK(value>.197);
    }
}

void pairGates(int e) {
    for (int k=0;k<5;++k) {
        variant=k;
        Scene f(90,60,-1);
        f.input.flags=0;
        f.input.petCount=k==0?1:2;
        f.input.screenCount=2;
        if (k==1) f.pets[1].anchor.x+=16*f.s;
        f.warm(); f.start(e,0,k==2?0:1);
        for (int j=0;j<240;++j) {
            f.tick();
            if (k<3) {
                CHECK(f.actors[0].partner<0 && !f.actors[0].event);
            } else if (f.actors[0].event==e) break;
        }
        if (k<3) continue;
        CHECK(f.actors[0].event==e);
        if (k==3) f.input.petCount=1;
        else f.pets[1].key=59;
        f.tick();
        CHECK(!f.actors[0].event && f.actors[0].partner<0 && !f.actors[1].event);
    }
}

// Place the free third pet directly in the path. It should move aside,
// turn to watch the performer and stay clear during the main action.
void spectator(int e,int direction) {
    Scene f(91,60,direction);
    f.input.petCount=3;
    f.input.flags=wall(e)?SCLivePerches:0;
    double line=direction*(wall(e)?3.42:1.70)*f.s;
    f.pets[2]={20,{line,4.35*f.s},f.s,SCSpeciesFox,0};
    f.warm(); f.start(e,0,1);
    int watching=0;
    for (int n=0;n<60*7;++n) {
        const auto before=f.actors[2].anchor;
        f.tick();
        const auto &performer=f.actors[0], &observer=f.actors[2];
        if (performer.event!=e || performer.eventPhase<.35) continue;
        if (performer.eventPhase>.68) break;
        CHECK(observer.visible && !observer.event && observer.partner==-1);
        CHECK(std::abs(observer.anchor.x-line)>(wall(e)?.99:1.68)*f.s);
        CHECK((performer.anchor.x-observer.anchor.x)*observer.yaw>0);
        CHECK(near(distance(before,observer.anchor),0));
        ++watching;
    }
    CHECK(watching>45);
}

void spontaneous() {
    // Only natural scheduling here. Count completed pairs, not requests or
    // staging frames. Plain perch jumps are a separate preference.
    for (int mode=0;mode<4;++mode) {
        variant=mode; event=0;
        const bool enabled=mode<2, reduced=mode==1;
        std::array<int,SCLiveEventCount> counts{};
        for (int seed=1;seed<=9;++seed) {
            Scene f(91,24,seed%2?1:-1,seed);
            f.input.petCount=2;
            f.input.flags=(enabled?SCLiveAutoEvents:0)|(reduced?SCLiveReduced:0)|
                          (mode==3?0:SCLivePerches);
            for (int i=0;i<2;++i) sc_living_habit(f.world,i,f.pets[i].key,0,SCLiveSocial,18);
            for (int n=0;n<24*180;++n) {
                auto before=f.actors[0],other=f.actors[1];
                f.tick();
                for (int i=0;i<2;++i) {
                    const auto &a=f.actors[i];
                    const auto &prev=i?other:before;
                    event=a.event;
                    if (social(event)) CHECK(enabled && a.partner==1-i);
                    if (wall(event) || event==SCLiveDuet) CHECK(enabled && !reduced);
                    if (prev.lead && prev.event && prev.event!=a.event && prev.eventPhase>.95)
                        ++counts[prev.event];
                }
            }
        }
        const char *labels[]={"Auto + Perches","Reduced + Auto + Perches","Perches only","All off"};
        std::printf("%s · %d climbs, %d slides, %d boops, %d duets\n",
            labels[mode],counts[SCLiveClimb],counts[SCLiveSlide],counts[SCLiveBoop],counts[SCLiveDuet]);
        if (enabled) CHECK(counts[SCLiveBoop]>0);
        if (enabled && !reduced) CHECK(counts[SCLiveDuet]>0 && counts[SCLiveClimb]>0 && counts[SCLiveSlide]>0);
    }
}

// Change the preference only after the lead has crossed the first third of
// an actual automatic action. A gentle nose touch may finish under Reduced.
void changePreference(bool reduce) {
    variant=reduce;
    std::array<bool,SCLiveEventCount> seen{};
    for (int seed=1;seed<=9;++seed) {
        Scene f(91,24,seed%2?1:-1,seed);
        f.input.petCount=2;
        f.input.flags=SCLiveAutoEvents|SCLivePerches;
        for (int i=0;i<2;++i) sc_living_habit(f.world,i,f.pets[i].key,0,SCLiveSocial,18);
        for (int n=0;n<24*180;++n) {
            f.tick();
            for (int i=0;i<2;++i) {
                const auto &a=f.actors[i];
                event=a.event;
                if (!a.lead || a.eventPhase<.34 || seen[event] || (!wall(event) && !social(event))) continue;
                seen[event]=true;
                const auto phase=a.eventPhase;
                f.input.flags=SCLivePerches|(reduce?SCLiveAutoEvents|SCLiveReduced:0);
                f.tick();
                if (reduce && event==SCLiveBoop) {
                    CHECK(a.event==event && a.eventPhase>phase && a.partner==1-i);
                } else {
                    CHECK(!a.event && !a.ledge && a.partner==-1);
                    if (social(event)) CHECK(!f.actors[1-i].event && f.actors[1-i].partner==-1);
                }
                if (seen[SCLiveBoop] && seen[SCLiveDuet] && seen[SCLiveClimb] && seen[SCLiveSlide]) return;
                f.input.flags=SCLiveAutoEvents|SCLivePerches;
                break;
            }
        }
    }
    CHECK(seen[SCLiveBoop] && seen[SCLiveDuet] && seen[SCLiveClimb] && seen[SCLiveSlide]);
}
}

int main() {
    for (int e:{SCLiveClimb,SCLiveSlide}) for (int dir:{-1,1}) {
        for (double size:{32.,84.,147.}) for (int rate:{24,60,144}) {
            traverse(e,size,rate,dir,.82,false);
            traverse(e,size,rate,dir,2.6,true);
            traverse(e,size,rate,dir,7.5,false);
        }
        unavailable(e,dir);
        follower(e,dir);
        interrupt(e,dir);
        resize(e,dir);
    }
    for (int e:{SCLiveBoop,SCLiveDuet}) {
        for (int dir:{-1,1}) for (int hz:{24,60,144}) for (int lead:{0,1})
            for (double ratio:{.78,1.,1.24}) pair(e,dir,hz,lead,ratio);
        pairGates(e);
    }
    for (int e:{SCLiveClimb,SCLiveSlide,SCLiveBoop,SCLiveDuet}) for (int dir:{-1,1}) spectator(e,dir);
    spontaneous();
    changePreference(false);
    changePreference(true);
    std::printf("WindowPlay PASS · %zu checks, %zu frames\n",checks,frames);
    return 0;
}
