// Pure Free Roam path checks. The only inputs are simulated work areas, opaque
// window rectangles and optional local .cat files. Run from the project root:
// c++ -std=c++17 -O2 -I Sources/ShadowCore/include Sources/ShadowCore/*.cpp Art/Checks/WallpaperPath.cpp -o /tmp/check-paper
// /tmp/check-paper Assets/Cats/{Shadow,Biscuit,Clover}.cat
#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
constexpr double tau=6.283185307179586, eps=1.e-7;
constexpr SCDisplay room{-1200,145,1200,720};
int checks=0, frames=0, passes=0;
struct Info {
    SCDisplay area{};
    double size=0, tempo=0;
    int side=0, rate=0, step=0;
} at;
#define CHECK(value) do { ++checks; if (!(value)) { \
    std::fprintf(stderr,"WallpaperPath line %d: %s, %.0fx%.0f, size %.2f, side %d, %d Hz at %.2fx, step %d\n", \
        __LINE__, #value, at.area.width, at.area.height, at.size, at.side, at.rate, at.tempo, at.step); \
    std::exit(1); } } while (0)
bool near(double a,double b) {return std::abs(a-b)<eps;}
bool unit(double x) {return x>=-eps && x<=1.+eps;}
double gap(SCPoint a,SCPoint b) {return std::hypot(a.x-b.x,a.y-b.y);}
bool paper(int move) {return move==SCRoamDive || move==SCRoamUnder || move==SCRoamEmerge;}

void valid(const SCRoamPaper &p) {
    CHECK(std::isfinite(p.dx+p.dy+p.pressureX+p.pressureY+p.heading+p.tread+p.curl+p.pinch));
    CHECK(unit(p.curl) && p.pinch>=0 && p.pinch<=1.851+eps);
}
struct Sample {
    SCRoamFrame f{};
    SCRoamPaper p{};
    SCPoint root() const {return {f.anchor.x+f.size*p.dx,f.anchor.y+f.size*p.dy};}
    SCPoint relief() const {return {f.anchor.x+f.size*p.pressureX,f.anchor.y+f.size*p.pressureY};}
};
double seam(SCDisplay area,int side) {return area.left+(side>0 ? area.width : 0.);}
struct Tour {
    SCRoam *route;
    SCRoamOptions options{};
    SCPoint origin{};
    SCPoint attention{};
    double size,dt;
    Tour(SCDisplay area,double requested,int side,int hz=60,double tempo=1.,uint32_t seed=1207)
        : route(sc_roam_create(seed)),size(sc_roam_fit(area,requested)),dt(1./hz) {
        at={area,size,tempo,side,hz,0};
        CHECK(size>=8 && route);
        origin={seam(area,side)-side*.94*size,area.top+area.height*.535};
        attention={area.left+.53*area.width,area.top+.43*area.height};
        options.wallpaper=options.windows=options.tricks=1;
        restart();
    }
    Tour(const Tour &)=delete;
    ~Tour() {sc_roam_destroy(route);}
    void restart() {
        sc_roam_start(route,at.area,size,origin,at.side*1.43);
        CHECK(sc_roam_fits(route,at.area,size));
    }
    void request(int move=SCRoamDive) {sc_roam_try(route,move);}
    void observe(const SCRoamSurface *windows=nullptr,int count=0) {
        sc_roam_observe(route,windows,count,at.step*dt);
    }
    Sample tick() {
        ++at.step;
        ++frames;
        auto f=sc_roam_advance(route,dt,at.tempo,attention,options);
        CHECK(f.move>=SCRoamWatch && f.move<=SCRoamNap);
        CHECK(f.clip>=0 && f.clip<SCClipCount && near(f.size,size));
        CHECK(std::isfinite(f.anchor.x+f.anchor.y+f.ground.x+f.ground.y+f.toy.x+f.toy.y+
                            f.age+f.yaw+f.pace+f.air+f.elapsed+f.beat+f.play+f.arc+f.contact+f.memePhase));
        CHECK(unit(f.phase) && unit(f.fold) && unit(f.sink) && unit(f.ripple));
        CHECK(f.pace>=0 && f.elapsed>=0 && f.age>=0);
        const auto b=at.area;
        CHECK(f.anchor.x>=b.left-eps && f.anchor.x<=b.left+b.width+eps);
        CHECK(f.anchor.y>=b.top-eps && f.anchor.y<=b.top+b.height+eps);
        auto p=sc_roam_paper(f);
        valid(p);
        if (paper(f.move)) {
            CHECK(!f.item && !f.meme && !f.ledge && !sc_roam_resting(f));
            CHECK(near(gap(f.ground,f.anchor),0));
            CHECK(std::abs(f.direction)<=1. && std::abs(p.heading)<=1.);
            if (f.move==SCRoamUnder) {
                CHECK(f.sink==1 && f.fold==0 && f.play==0);
            } else {
                const double edge=f.anchor.x+f.direction*size*.94;
                CHECK(near(edge,seam(b,int(f.direction))));
            }
        }
        return {f,p};
    }
    void frozen(const Sample &a) {
        auto f=sc_roam_advance(route,0,at.tempo,attention,options);
        const auto p=sc_roam_paper(f);
        CHECK(f.move==a.f.move && f.age==a.f.age && f.phase==a.f.phase && f.elapsed==a.f.elapsed);
        CHECK(f.anchor.x==a.f.anchor.x && f.anchor.y==a.f.anchor.y && f.yaw==a.f.yaw);
        CHECK(p.dx==a.p.dx && p.dy==a.p.dy && p.pressureX==a.p.pressureX && p.pressureY==a.p.pressureY);
        CHECK(p.heading==a.p.heading && p.tread==a.p.tread && p.pinch==a.p.pinch && p.curl==a.p.curl);
    }
};

// Match the existing Mac and Windows fixtures, allowing time for a planted stride on the whole display.
// A panel covering one side leaves only a 45 point gap for the curl.
void established() {
    const SCRoamSurface full{1,room,1},partial{1,{-920,145,875,720},1};
    for (int pass=0;pass<4;++pass) {
        Tour r(room,112,-1,90);
        r.origin={-976,704};
        sc_roam_start(r.route,room,112,r.origin,0.);
        r.attention=r.origin;
        if (pass==1) r.observe(&partial,1);
        else if (pass==2) r.observe(&full,1);
        else r.observe();
        r.request();
        int entrance=0,exit=0;
        bool entered=false, lifted=false, returned=false, travelling=false, visible=false;
        double first=0;
        for (int j=0;j<90*14;++j) {
            if (pass==3 && j==12) r.observe(&full,1);
            auto f=r.tick().f;
            if (f.move==SCRoamDive || f.move==SCRoamEmerge) {
                if (pass==1 && f.direction>0) CHECK(f.fold*1.1*f.size<43.01);
                if (f.fold>.22) (f.move==SCRoamDive ? entrance:exit)=int(f.direction);
                lifted|=f.fold>.28;
                entered|=f.move==SCRoamDive && f.sink>.60;
                returned|=f.move==SCRoamEmerge && f.sink<.35;
            } else if (f.move==SCRoamUnder) {
                if (!first) first=f.anchor.x;
                travelling|=f.ripple>.3 && std::abs(f.anchor.x-first)>.3*f.size;
                visible|=f.ripple>.3 && std::abs(f.anchor.x-room.left)>165;
            }
        }
        if (pass<2) {
            CHECK(entrance && exit && exit==-entrance);
            CHECK(lifted && entered && returned && travelling && visible);
        } else CHECK(!entrance && !exit && !lifted && !entered && !returned && !travelling && !visible);
    }
}

struct Metrics {
    double visible=0, relief=0, sink=0, curl=0, flick=0, travel=0, tread=0;
    double entry=0, buried=0, emerged=0, exit=0, maxDX=0, maxDY=0, maxPX=0, maxPY=0;
} peaks;

void path(SCDisplay area,double requested,int side,int rate,double tempo, SCModel *model=nullptr) {
    Tour r(area,requested,side,rate,tempo);
    const auto size=r.size;
    SCCompanion *engine=nullptr;
    auto opt=sc_defaults();
    opt.size=size;
    if (model) {
        engine=sc_create(381);
        CHECK(engine);
        sc_use_model(engine,model);
    }
    const double dt=std::clamp(std::sqrt(tempo),.72,1.42)/rate;
    auto prev=r.tick();
    r.request();
    int last=0;
    bool lifted=false, tucked=false, returned=false, visible=false;
    for (int j=0;j<rate*(26+int(area.width/size+area.height/size));++j) {
        auto q=r.tick();
        const auto &f=q.f;
        if (engine) {
            SCPortrait portrait{};
            const auto out=sc_roam_pose(engine,f,opt,f.age,&portrait);
            CHECK(std::isfinite(out.anchor.x+out.anchor.y+out.lift+portrait.head.x+portrait.head.y+
                                portrait.yaw+portrait.span+portrait.expressionPhase));
            CHECK(portrait.boneCount>0 && portrait.boneCount<=SCBoneLimit);
            for (int k=0;k<portrait.boneCount;++k) {
                double sum=0;
                for (float x:portrait.skin[k]) sum+=x;
                CHECK(std::isfinite(sum));
            }
        }
        if (paper(f.move) && j%37==7) r.frozen(q);
        CHECK(near(f.age-prev.f.age,dt));
        if (paper(f.move)) {
            CHECK(near(q.p.curl,f.fold));
            CHECK(std::abs(q.p.dx)<2 && std::abs(q.p.dy)<.15);
            CHECK(std::abs(q.p.pressureX)<.75 && std::abs(q.p.pressureY)<.12);
            CHECK(std::abs(q.p.tread)<=tau*.5+eps && near(q.p.heading,-side));
        }
        CHECK(f.elapsed>=0 && f.phase>=0 && f.phase<1.);
        const double root=gap(prev.root(),q.root())/size;
        const double relief=gap(prev.relief(),q.relief())/size;
        auto maximum=[](double &peak, double v){peak=std::max(peak,std::abs(v));};
        if (f.move!=prev.f.move && (paper(f.move) || paper(prev.f.move))) {
            if (f.move==SCRoamDive) maximum(peaks.entry,root);
            if (f.move==SCRoamUnder) maximum(peaks.buried,relief);
            if (f.move==SCRoamEmerge) maximum(peaks.emerged,relief);
            if (prev.f.move==SCRoamEmerge) maximum(peaks.exit,root);
        }
        if (f.sink<.999 && prev.f.sink<.999) {
            CHECK(root<=4.*dt+eps);
            CHECK(std::abs(std::remainder(f.yaw-prev.f.yaw,tau))<=7.*dt+eps);
            maximum(peaks.visible,root/dt);
            maximum(peaks.flick,std::remainder(f.yaw-prev.f.yaw,tau)/dt);
        }
        if (f.ripple>.02 && prev.f.ripple>.02) {
            if (f.move == prev.f.move && (f.move==SCRoamDive || f.move==SCRoamEmerge)) {
                const double travel=std::abs(q.p.pressureX-prev.p.pressureX);
                CHECK(near(f.beat-prev.f.beat,travel*tau/.88));
            }
            CHECK(relief*size<=.8*dt*std::hypot(area.width,area.height)+eps);
            CHECK(std::abs(std::remainder(q.p.tread-prev.p.tread,tau))<=20.*dt+eps);
            maximum(peaks.relief,relief*size/(dt*std::hypot(area.width,area.height)));
            maximum(peaks.tread,std::remainder(q.p.tread-prev.p.tread,tau)/dt);
        }
        CHECK(std::abs(f.sink-prev.f.sink)<=2.2*dt+eps);
        CHECK(std::abs(q.p.curl-prev.p.curl)<=4.2*dt+eps);
        CHECK(gap(f.anchor,prev.f.anchor)<=.8*dt*std::hypot(area.width,area.height)+eps);
        maximum(peaks.sink,(f.sink-prev.f.sink)/dt);
        maximum(peaks.curl,(q.p.curl-prev.p.curl)/dt);
        maximum(peaks.travel,gap(f.anchor,prev.f.anchor)/(dt*std::hypot(area.width,area.height)));
        maximum(peaks.maxDX,q.p.dx);
        maximum(peaks.maxDY,q.p.dy);
        maximum(peaks.maxPX,q.p.pressureX);
        maximum(peaks.maxPY,q.p.pressureY);
        if (f.move==SCRoamDive) {
            CHECK(last<=1 && f.direction==side);
            CHECK(f.clip==SCDuck && f.sink>=prev.f.sink-eps);
            if (!last) CHECK(root<.02);
            CHECK(near(f.anchor.y,area.top+area.height-.38*size));
            lifted|=f.fold>.45;
            tucked|=f.sink>.98;
            last=1;
        } else if (f.move==SCRoamUnder) {
            CHECK(last==1 || last==2);
            if (last==1) CHECK(relief<.015);
            if (last==2) {
                // While crossing, one cycle of travel plants both diagonals.
                const double distance=std::abs(f.anchor.x-prev.f.anchor.x)/size;
                CHECK(std::abs(f.beat-prev.f.beat-distance*tau/.88)<.00005);
            }
            visible|=f.ripple>.6;
            last=2;
        } else if (f.move==SCRoamEmerge) {
            CHECK((last==2 || last==3) && f.direction==-side);
            CHECK(f.clip==SCPeek && f.sink<=prev.f.sink+eps);
            CHECK(near(f.anchor.y,area.top+area.height-.38*size));
            if (last==2) CHECK(relief<.015);
            returned|=f.sink<.04;
            last=3;
        } else if (last) {
            CHECK(last==3 && root<.02);
            last=4;
            break;
        }
        prev=q;
    }
    CHECK(last==4 && lifted && tucked && returned && visible);
    if (engine) sc_destroy(engine);
    ++passes;
}

// When only the entrance is exposed, travel in a smooth loop and turn the
// silhouette in the middle instead of swapping its facing at the very end.
void singleEdge(int side) {
    Tour r(room,112,side,120);
    SCDisplay mask=room;
    mask.width*=.47;
    if (side<0) mask.left+=room.width-mask.width;
    SCRoamSurface window{1,mask,1};
    r.observe(&window,1);
    r.request();
    bool entered=false,exit=false,leftEdge=false,back=false,turn=false;
    double furthest=0;
    auto previous=r.tick();
    for (int j=0;j<120*15;++j) {
        const auto q=r.tick();
        if (q.f.move==SCRoamDive) entered|=q.f.direction==side && q.f.fold>.65;
        if (q.f.move==SCRoamUnder) {
            CHECK(near(q.p.heading,q.f.direction));
            CHECK(std::abs(q.p.heading-previous.p.heading)<.15);
            leftEdge|=q.p.heading*side<-.98;
            back|=q.p.heading*side>.98;
            turn|=std::abs(q.p.heading)<.05;
            furthest=std::max(furthest,std::abs(r.origin.x-q.f.anchor.x)/r.size);
        }
        if (q.f.move==SCRoamEmerge) {
            CHECK(q.f.direction==side);
            exit|=q.f.fold>.5;
        }
        if (exit && !paper(q.f.move)) break;
        previous=q;
    }
    CHECK(entered && exit && leftEdge && back && turn && furthest>1.);
}

void covers(int side) {
    Tour r(room,96,side);
    const SCRoamSurface covered{1,room,1};
    const SCRoamSurface invalid[]={{2,{0,0,-5,9},1},
                                  {3,{0,0,std::numeric_limits<double>::infinity(),1},0}};
    r.observe(invalid,2);
    r.request();
    bool dive=false,under=false,emerge=false,done=false;
    for (int step=0;step<1200;++step) {
        auto q=r.tick();
        if ((q.f.move==SCRoamDive && !dive) || (q.f.move==SCRoamEmerge && !emerge)) {
            if (q.f.fold<.5) continue;
            r.observe(&covered,1);
            auto masked=r.tick();
            CHECK(masked.f.fold==0. && masked.p.curl==0.);
            CHECK(near(gap(masked.f.anchor,q.f.anchor),0));
            r.observe();
            CHECK(r.tick().p.curl>.35);
            (q.f.move==SCRoamDive ? dive:emerge)=true;
        } else if (q.f.move==SCRoamUnder && !under && std::abs(q.f.anchor.x+600.)<50.) {
            r.observe(&covered,1);
            const auto masked=r.tick();
            CHECK(masked.f.ripple==0 && masked.f.sink==1.);
            r.observe();
            CHECK(r.tick().f.ripple>.95);
            under=true;
        } else if (emerge && !paper(q.f.move)) {done=true;break;}
    }
    CHECK(dive && under && emerge && done);
}

void interrupt(int stage,int what) {
    Tour r(room,112,-1,90);
    r.options.play=1;
    r.request();
    bool changed=false, surfaced=false,finished=false;
    for (int j=0;j<90*22;++j) {
        auto q=r.tick();
        if (!changed && q.f.move==stage && q.f.elapsed>.32) {
            changed=true;
            switch (what) {
                case 0: // A queued performance waits for all hidden poses to finish.
                    sc_roam_memes(r.route,SCSpeciesCat);
                    CHECK(sc_roam_try_meme(r.route,0));
                    break;
                case 1:
                    r.request(SCRoamToss);
                    break;
                case 2:
                    r.options.tricks=r.options.wallpaper=0;
                    break;
                case 3:
                    r.options.visiting=1;
                    r.options.visitor=r.attention;
                    break;
                case 4:
                    sc_roam_stop(r.route);
                    CHECK(!sc_roam_fits(r.route,room,r.size) && !sc_roam_asks(r.route,1e6));
                    CHECK(!sc_roam_advance(r.route,r.dt,1.,r.attention,r.options).size);
                    r.restart();
                    q=r.tick();
                    CHECK(q.f.move==SCRoamWatch && !q.f.ripple && !q.f.sink && !q.p.curl);
                    CHECK(!q.p.dx && !q.p.dy && !q.p.pressureX && !q.p.pressureY);
                    return;
            }
        }
        if (!changed) continue;
        surfaced|=q.f.move==SCRoamEmerge && q.f.sink<.05;
        if (!surfaced) CHECK(paper(q.f.move) && !q.f.meme && !q.f.item);
        if (!paper(q.f.move) && surfaced) {
            if (what==0) finished=q.f.meme>0;
            if (what==1) finished=q.f.move==SCRoamToss && q.f.item==SCRoamBall;
            if (what==2) finished=true;
            if (what==3) finished=q.f.move==SCRoamWatch && q.f.clip==SCPerk;
            if (finished) break;
        }
    }
    CHECK(changed && surfaced && finished);
    if (what==2) for (int i=0;i<90*51;++i) CHECK(!paper(r.tick().f.move));
}

// Check contact on the same route the settings rehearsal uses. Once
// the nose is through, the peek must stay clear of the returning lip.
void contact(int side) {
    Tour tour(room,112.,side,120,1.);
    tour.tick();
    tour.request();
    bool touched=false, drew=false, peep=false, lifted=false;
    double approach=0;
    for (int i=0;i<2400;++i) {
        const auto q=tour.tick();
        const auto &f=q.f;
        if (f.move==SCRoamDive) {
            const double u=f.elapsed/2.55;
            if (u<.145) CHECK(!f.fold && !f.ripple);
            if (!touched && f.fold>.01) {
                approach=std::abs(q.p.dx);
                CHECK(approach>.41);
                touched=true;
            }
            if (u>.309 && u<.34) {
                CHECK(approach-std::abs(q.p.dx)>.078 && f.fold>.49);
                drew=true;
            }
            if (u>.437 && u<.478) {
                CHECK(f.fold>.87 && f.ripple==0);
                lifted=true;
            }
        }
        if (f.move==SCRoamEmerge) {
            const double u=f.elapsed/2.15;
            if (u>.34 && u<.462) {
                CHECK(std::abs(q.p.dx)<.50 && f.ripple==0 && f.fold>.58);
                peep=true;
            }
        } else if (peep) break;
    }
    CHECK(touched && drew && peep && lifted);
}

// Reflect the visible offset and pressure trace without reversing time.
// Both directions must retain anticipation, lift and the settling pull.
void reflection(int move) {
    SCRoamFrame f{};
    f.move=move;
    f.size=94;
    f.fold=.60;
    f.sink=.35;
    bool pull=false,rebound=false,up=false;
    for (int j=0;j<=320;++j) {
        f.age=12.+j/120.;
        f.elapsed=j/120.;
        f.direction=1;
        auto right=sc_roam_paper(f);
        f.direction=-1;
        auto left=sc_roam_paper(f);
        valid(left);
        valid(right);
        CHECK(near(right.dx,-left.dx) && near(right.dy,left.dy));
        CHECK(near(right.pressureX,-left.pressureX) && near(right.pressureY,left.pressureY));
        CHECK(near(right.tread,left.tread) && near(right.heading,-left.heading));
        CHECK(near(left.curl,f.fold) && near(right.curl,f.fold));
        pull|=right.pinch>.1;
        rebound|=right.pinch>(move==SCRoamDive?1.80:1.20);
        up|=right.dy<-.025;
    }
    CHECK(pull && rebound && up);
}

void robust() {
    constexpr double nan=std::numeric_limits<double>::quiet_NaN();
    constexpr double inf=std::numeric_limits<double>::infinity();
    SCRoamFrame f{};
    valid(sc_roam_paper(f));
    f.size=112;
    f.direction=-1;
    f.elapsed=.29;
    f.fold=.52;
    f.sink=.12;
    for (int move:{SCRoamWalk,SCRoamWatch,SCRoamToss,SCRoamPerch,SCRoamJump,SCRoamNap}) {
        f.move=move;
        auto p=sc_roam_paper(f);
        CHECK(!p.curl && !p.pinch && !p.dx && !p.dy && !p.pressureX && !p.pressureY && !p.tread && !p.heading);
    }
    for (int move:{SCRoamDive,SCRoamUnder,SCRoamEmerge}) {
        f.move=move;
        auto huge=f;
        huge.age=std::numeric_limits<double>::max()/2;
        valid(sc_roam_paper(huge)); // Finite age, overflowing cycle calculation.
        for (double bad:{nan,inf,-inf}) {
            for (auto member:{&SCRoamFrame::size,&SCRoamFrame::elapsed,&SCRoamFrame::age,&SCRoamFrame::direction,
                              &SCRoamFrame::fold,&SCRoamFrame::sink,&SCRoamFrame::beat}) {
                auto input=f;
                input.*member=bad;
                valid(sc_roam_paper(input));
            }
        }
    }
    Tour r(room,96,-1);
    r.request();
    auto now=r.tick();
    CHECK(sc_roam_advance(r.route,nan,1.,r.attention,r.options).size==0);
    CHECK(sc_roam_advance(r.route,1.,inf,r.attention,r.options).size==0);
    r.frozen(now);
}

} // namespace
int main(int argc,char **argv) {
    established();
    for (int side:{-1,1}) {singleEdge(side);covers(side);contact(side);}
    for (int move:{SCRoamDive,SCRoamUnder,SCRoamEmerge})
        for (int what=0;what<5;++what) interrupt(move,what);
    reflection(SCRoamDive);
    reflection(SCRoamEmerge);
    robust();
    for (auto layout:std::array<SCDisplay,5>{room,SCDisplay{1280,-740,824,1536},
            SCDisplay{-3400,-360,3440,1440},SCDisplay{30,70,340,258},SCDisplay{-20,-1900,290,910}})
        for (double size:{25.,48.,94.,112.,180.,300.})
            for (int rate:{24,30,60,90,120,144})
                for (double tempo:{.2,.75,1.,2.,5.})
                    for (int side:{-1,1}) path(layout,size,side,rate,tempo);
    for (int i=1;i<argc;++i) {
        auto model=sc_model_open(argv[i]);
        CHECK(model);
        for (int side:{-1,1}) path(room,112.,side,60,1.,model);
        sc_model_close(model);
    }
    std::printf("Peaks entry %.5f, buried %.5f, emerge %.5f, exit %.5f. Visible %.5f, relief %.5f, curl %.5f, sink %.5f, yaw %.5f, travel %.5f, tread %.5f. Offset %.3f %.3f %.3f %.3f\n",
        peaks.entry,peaks.buried,peaks.emerged,peaks.exit,peaks.visible,peaks.relief,peaks.curl,peaks.sink,
        peaks.flick,peaks.travel,peaks.tread,peaks.maxDX,peaks.maxDY,peaks.maxPX,peaks.maxPY);
    std::printf("Wallpaper route PASS · %d assertions, %d frames, %d traversals, %d physical models\n",checks,frames,passes,argc-1);
}
