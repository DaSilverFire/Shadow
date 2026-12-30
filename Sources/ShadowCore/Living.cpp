// Living Desktop uses snapshots of allowed rectangles and opaque surface
// handles. It owns no windows or input, and never stores the host's buffers.
#include "Living.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace {
using Point = SCPoint;
using Rect = SCDisplay;
using Window = SCRoamSurface;
using Input = SCLivingInput;
using Key = uintptr_t;
constexpr int actors=SCLivePetLimit, items=SCLivePropLimit;
constexpr double pi=3.141592653589793, tau=2*pi;
constexpr unsigned buttons=31;

Point operator+(Point a,Point b) { return {a.x+b.x,a.y+b.y}; }
Point operator-(Point a,Point b) { return {a.x-b.x,a.y-b.y}; }
Point operator*(Point a,double f) { return {a.x*f,a.y*f}; }
double length(Point a) { return std::sqrt(a.x*a.x+a.y*a.y); }
double limit(double x,double lo,double hi) { return std::clamp(x,lo,hi); }
Point clipped(Point v,double maximum) {
    const double d=length(v);
    return d>maximum ? v*(maximum/d) : v;
}
double ease(double a,double b,double x) {
    double t=limit((x-a)/(b-a),0.,1.);
    return t*t*(3-2*t);
}
double mix(double a,double b,double t) { return a+(b-a)*t; }
double wrap(double a) { return a-std::floor(a); }
double angle(double a) { return std::remainder(a,tau); }
bool finitePoint(Point p) { return std::abs(p.x)<1.e7 && std::abs(p.y)<1.e7; }
bool real(Rect b) {
    return finitePoint({b.left,b.top}) && b.width>0 && b.height>0 && b.width<1.e6 && b.height<1.e6;
}
double right(Rect b) { return b.left+b.width; }
double bottom(Rect b) { return b.top+b.height; }
bool inside(Rect b,Point p) {
    return p.x>=b.left && p.x<right(b) && p.y>=b.top && p.y<bottom(b);
}
struct Trait {
    double speed, pause, restless, friendly;
};
// Natural, shy, energetic, chaotic, affectionate, lazy, curious.
constexpr Trait traits[]={
    {1.,1.,1.,.49},{.78,1.34,.68,.19},{1.24,.65,1.38,.57},{1.16,.55,1.61,.68},
    {.89,.86,.97,.90},{.63,1.85,.60,.43},{1.02,.84,1.10,.53}
};
constexpr int furnitureEvent[]={0,SCLiveBed,SCLiveScratch,SCLiveEat,SCLiveTunnel,SCLiveToy,SCLiveBoxNap};
bool pairEvent(int e) {
    return (e>=SCLiveChase && e<=SCLiveSleepTogether) || e==SCLiveCompete || e==SCLiveTag ||
           e==SCLiveHighFive || e==SCLiveLeapfrog || e==SCLiveBoop || e==SCLiveDuet;
}
bool alongSide(int e) { return e==SCLiveClimb || e==SCLiveSlide; }
bool gentleAction(int e) {
    return e==SCLiveCuddle || e==SCLiveGroom || e==SCLiveSleepTogether || e==SCLiveBoop ||
           e==SCLiveBed || e==SCLiveBoxNap || e==SCLiveEat || e==SCLiveScratch || e==SCLiveToy;
}
bool onRail(int e) { return e==SCLiveBalance || e==SCLiveLedgePeek; }
bool followsPointer(int e) { return e==SCLivePounce || e==SCLiveOrbit || e==SCLiveMimic || e==SCLiveCompete; }
bool nap(int e) { return e==SCLiveSleepTogether || e==SCLiveBoxNap || e==SCLiveBed; }
bool airborne(int e) { return e==SCLiveToss || e==SCLiveFall || e==SCLiveJump; }
bool involvesItem(int e) { return e==SCLiveKnock || (e>=SCLiveBoxNap && e<=SCLiveToy); }

// Gestures belong to the live scene only. Keep just a short sequence of
// distance-spaced points, discarding it across pauses, drags and displays.
struct PointerPath {
    struct Sample { Point p; double time; };
    std::array<Sample,72> samples{};
    unsigned count=0;
    double ready=0;
    int display=-1;

    int feed(Point point, int index, double now, double size) {
        const double unit=limit(size,42.,130.);
        if (now<ready) return 0;
        if (display!=index || (count && (now-samples[count-1].time>.32 ||
            now<samples[count-1].time || length(point-samples[count-1].p)>1.9*unit))) count=0;
        display=index;
        if (count && length(point-samples[count-1].p)<unit*.075) return 0;
        unsigned drop=count==samples.size() ? 1:0;
        while (drop<count && now-samples[drop].time>1.52) ++drop;
        if (drop) {
            std::move(samples.begin()+drop,samples.begin()+count,samples.begin());
            count-=drop;
        }
        samples[count++]={point,now};
        if (count<7) return 0;
        // Read backward from the newest sample. A leading move into the
        // play space must not swallow the circle or become an extra swing.
        double left=point.x,rightEdge=point.x,top=point.y,base=point.y;
        double swept=0.,distance=0.,extreme=point.x;
        int direction=0,legs=0;
        for (int i=int(count)-2;i>=0;--i) {
            const Point p=samples[i].p,previous=samples[i+1].p;
            const double age=now-samples[i].time;
            left=std::min(left,p.x);rightEdge=std::max(rightEdge,p.x);
            top=std::min(top,p.y);base=std::max(base,p.y);
            const double w=rightEdge-left,h=base-top;
            distance+=length(previous-p);
            Point a=previous-point,b=p-point;
            swept+=a.x*b.y-a.y*b.x;
            if (direction*(p.x-extreme)>0) extreme=p.x;
            if (std::abs(p.x-extreme)>.56*unit) {
                direction=p.x>extreme ? 1:-1;
                extreme=p.x;
                ++legs;
            }
            if (age<.20) continue;
            if (age<=1.05 && legs>=4 && h<std::min(w*.44,.51*unit) && w<3.8*unit)
                return SCLivePounce;
            if (count-i>=11 && std::min(w,h)>.76*unit && std::min(w,h)>.57*std::max(w,h)
                && length(p-point)<.25*std::min(w,h) && std::abs(swept)>1.21*w*h &&
                std::abs(swept)*tau>.68*distance*distance) return SCLiveOrbit;
        }
        return 0;
    }
};
struct Request { int event=0, actor=-1, partner=-1; Key prop=0; };
struct Support {
    Key key=0;
    double fraction=0;
    void place(const Window *w,Point p) {
        key=w ? w->key : 0;
        fraction=w ? limit((p.x-w->box.left)/w->box.width,0.,1.) : 0.;
    }
    Point at(const Window &w) const { return {w.box.left+w.box.width*fraction,w.box.top}; }
};

struct Body {
    Key key=0;
    double size=0, yaw=0, fade=0, wait=0, stride=0, clipTime=0, cooldown=0;
    int species=0, personality=0, clip=SCIdle, move=SCLiveRest;
    Point p{},velocity{}, target{};
    Support support;
    bool walking=false, returning=false, present=false;
    // Both members share one performance clock, advanced by the initiator.
    int event=0, partner=-1;
    bool lead=false, staging=false, demo=false, gestureDriven=false;
    Key prop=0,wall=0;
    double elapsed=0, duration=0, approach=0, side=1, lift=0, opacity=1;
    Point center{}, from{};
    Support landing;
    double height=0, flight=0, heading=0, wallDepth=0;
    const Trait &trait() const { return traits[personality]; }
    double t() const { return duration>0 ? limit(elapsed/duration,0.,1.) : 0.; }
    Point feet() const { return {p.x,p.y-lift}; }
    bool free() const { return present && !event && !returning && cooldown<=0.; }
    void face(double targetYaw,double dt) {
        yaw=angle(yaw+angle(targetYaw-yaw)*(-std::expm1(-13*dt)));
    }
};

struct Object {
    SCLivingItem source{};
    Point p{},speed{};
    Support support;
    double size=0, angle=0, fade=0, settling=0;
    bool falling=false, shown=false;
};
struct Arena {
    Rect displays[SCLiveScreenLimit]{};
    int count=0;
    const Window *windows=nullptr;
    int windowsCount=0;
    explicit Arena(const Input &in) {
        if (in.paused || !in.screens || in.screenCount<1 || in.screenCount>SCLiveScreenLimit) return;
        for (int i=0;i<in.screenCount;++i)
            if (real(in.screens[i])) displays[count++]=in.screens[i];
        if ((in.flags&SCLivePerches) && in.windows && in.windowCount>0 && in.windowCount<=SCLiveWindowLimit) {
            windows=in.windows;
            windowsCount=in.windowCount;
        }
    }
    bool fits(int i,double size) const {
        return i>=0 && displays[i].width>1.48*size && displays[i].height>1.53*size;
    }
    int screen(Point p,double size=0) const {
        for (int i=0;i<count;++i) if (inside(displays[i],p) && fits(i,size)) return i;
        return -1;
    }
    int first(double size) const {
        for (int i=0;i<count;++i) if (fits(i,size)) return i;
        return -1;
    }
    Point inset(Point p,int i,double size) const {
        auto b=displays[i];
        return {limit(p.x,b.left+.69*size,right(b)-.69*size),
                limit(p.y,b.top+1.17*size,bottom(b)-.23*size)};
    }
    bool safe(Point p,double size) const {
        int i=screen(p,size);
        if (i<0) return false;
        if (length(inset(p,i,size)-p)<1.e-6) return true;
        // A crossing may straddle a shared edge. No corner of the clearance
        // box is allowed to fall onto an absent or protected monitor.
        for (double x:{-.67,0.,.67})
            for (double y:{-1.155,0.,.218})
                if (screen(p+Point{x,y}*size)<0) return false;
        return true;
    }
    // Shortest chain of adjacent rectangles, with a wide enough opening
    // for the whole pet. The next goal lies just inside the next display.
    bool gate(int src,int dst,double size,Point at,Point &via) const {
        auto a=displays[src], b=displays[dst];
        if (!fits(src,size) || !fits(dst,size)) return false;
        bool east=std::abs(right(a)-b.left)<.01, west=std::abs(a.left-right(b))<.01;
        if (east || west) {
            double lo=std::max(a.top,b.top)+1.23*size, hi=std::min(bottom(a),bottom(b))-.29*size;
            if (lo>hi) return false;
            via={east ? b.left+.76*size : right(b)-.76*size,limit(at.y,lo,hi)};
            if (std::abs(via.y-at.y)>.035*size) via.x=east ? right(a)-.75*size : a.left+.75*size;
            return true;
        }
        bool down=std::abs(bottom(a)-b.top)<.01, up=std::abs(a.top-bottom(b))<.01;
        if (!up && !down) return false;
        double lo=std::max(a.left,b.left)+.76*size, hi=std::min(right(a),right(b))-.76*size;
        if (lo>hi) return false;
        via={limit(at.x,lo,hi),down ? b.top+1.20*size : bottom(b)-.30*size};
        if (std::abs(via.x-at.x)>.035*size) via.y=down ? bottom(a)-.30*size : a.top+1.20*size;
        return true;
    }
    bool route(Point at,Point goal,double size,Point &via) const {
        int start=screen(at,size), end=screen(goal,size);
        if (start<0 || end<0) return false;
        if (start==end) { via=inset(goal,end,size); return true; }
        int list[SCLiveScreenLimit]={start}, back[SCLiveScreenLimit]{};
        int tail=1;
        back[start]=-1;
        for (int i=0;i<tail;++i) {
            for (int j=0;j<count;++j) {
                Point test{};
                if (back[j] || !gate(list[i],j,size,at,test)) continue;
                back[j]=list[i]+1;
                if (j==end) {
                    int first=end;
                    while (back[first]-1!=start) first=back[first]-1;
                    return gate(start,first,size,at,via);
                }
                list[tail++]=j;
            }
        }
        return false;
    }
    const Window *find(Key key) const {
        if (key) for (int i=0;i<windowsCount;++i)
            if (windows[i].key==key && windows[i].perch && real(windows[i].box)) return windows+i;
        return nullptr;
    }
    bool clear(const Window *window,Point p,double size) const {
        if (!window || !safe(p,size)) return false;
        double radius=.38*size;
        if (p.x-radius<window->box.left || p.x+radius>right(window->box)) return false;
        for (int j=0;j<windowsCount && windows+j!=window;++j) {
            const auto b=windows[j].box;
            if (real(b) && b.top<p.y && bottom(b)>p.y-size*.6 &&
                b.left<p.x+radius && right(b)>p.x-radius) return false;
        }
        return true;
    }
    const Window *below(Point before, Point after,double size,Key ignore=0) const {
        const Window *best=nullptr;
        for (int i=0;i<windowsCount;++i) {
            auto &w=windows[i];
            if (!w.key || w.key==ignore || !w.perch || !real(w.box) ||
                w.box.top<before.y || w.box.top>after.y || (best && w.box.top>=best->box.top)) continue;
            if (clear(&w,{after.x,w.box.top},size)) best=&w;
        }
        return best;
    }
};
} // namespace

struct SCLivingWorld {
    uint64_t seed, rng;
    explicit SCLivingWorld(uint64_t value) : seed(value), rng(value) {}
    struct Habit {
        Key pet=0, favorite=0;
        int routine=SCLiveClassic, hour=-1;
    } habit[actors]{};
    Body pet[actors]{};
    Object prop[items]{};
    Request request{};
    PointerPath gestures{};
    double last=0, quiet=0, next=3.6, grabAge=0;
    bool running=false, known=false, tracking=false;
    Point pointer{}, offset{}, motion{};
    int grabbed=-1;
    uint32_t latch=0;
    Key survey[SCLiveWindowLimit]{};
    int surveyCount=0;

    // The same seed and observations produce the same scene on both systems.
    double random(double a,double b) {
        uint64_t k=(rng+=0x9e3779b97f4a7c15ULL);
        k=(k^(k>>30))*0xbf58476d1ce4e5b9ULL;
        k=(k^(k>>27))*0x94d049bb133111ebULL;
        return mix(a,b,double((k^(k>>31))>>11)/9007199254740992.);
    }
    int pick(int count) { return int(random(0,count)); }
    Object *item(Key key) {
        if (key) for (auto &o:prop) if (o.shown && o.source.key==key) return &o;
        return nullptr;
    }
    bool reserved(Key key) const {
        for (auto &a:pet) if (a.present && a.event && a.prop==key) return true;
        return false;
    }
    void clear(int i,bool home=true) {
        auto &a=pet[i];
        a.event=0;
        a.partner=-1;
        a.prop=0;
        a.wall=0;
        a.lead=a.staging=a.demo=a.walking=a.gestureDriven=false;
        a.returning=!i && tracking && home;
        if (a.returning) a.support={};
        a.wait=random(1.6,4.7)*a.trait().pause;
        a.cooldown=a.wait;
        a.p=a.feet();
        a.lift=0;
        a.opacity=1;
        a.elapsed=a.duration=a.approach=0;
        a.landing={};
        a.velocity={};
        if (grabbed==i) grabbed=-1;
    }
    void stop(int i) {
        int other=pet[i].partner;
        if (other>=0 && pet[other].partner==i) clear(other);
        clear(i);
    }
    void lose(int i) {
        stop(i);
        pet[i].present=false;
        pet[i].support={};
        pet[i].fade=0;
    }
    void flight(int i,int event,Point velocity={}) {
        stop(i);
        auto &a=pet[i];
        a.event=event;
        a.returning=false;
        a.duration=event==SCLiveFall ? 1.48 : 1.95;
        a.lead=true;
        a.from=a.p;
        a.velocity=velocity;
        a.support={};
        a.landing={};
        a.move=SCLiveAir;
        a.side=velocity.x<0 ? -1 : 1;
    }
    void hopDown(int i) {
        // An intentional departure must not land on the very same edge.
        Key ledge=pet[i].support.key;
        flight(i,SCLiveFall);
        pet[i].landing.key=ledge;
    }
    void jump(int i,Point goal,const Window *w) {
        flight(i,SCLiveJump);
        auto &a=pet[i];
        prepareLeap(a,goal,w);
        a.duration=a.flight+.23;
    }
    void prepareLeap(Body &a,Point goal,const Window *w) {
        double d=length(goal-a.from)/a.size;
        a.target=goal;
        a.height=a.size*limit(.32+d*.13,.37,1.2);
        a.flight=limit(.32+.097*d,.40,1.12);
        a.landing.place(w,goal);
        if (!a.staging) a.side=goal.x<a.p.x?-1:1;
    }

    bool settle(const Arena &area,Point &p,Point &v,double scale,double dt,Support &support,Key ignore=0) {
        int current=area.screen(p,scale);
        if (current<0) return false;
        auto screen=area.displays[current];
        auto a=p;
        v.y=std::min(v.y+dt*scale*15.,scale*11.);
        v.x*=std::exp(-1.5*dt);
        Point q=p+v*dt;
        if (q.y < screen.top+1.17*scale) {
            q.y=screen.top+1.17*scale;
            v.y=std::max(0.,v.y)*.22;
        }
        auto edge=area.inset(q,current,scale);
        if (q.x!=edge.x) {
            q.x=edge.x;
            v.x*=-.31;
        }
        if (auto w=area.below(a,q,scale,ignore)) {
            p={q.x,w->box.top};
            support.place(w,p);
            v={};
            return true;
        }
        if (q.y>=bottom(screen)-.23*scale) {
            p=edge;
            support={};
            v={};
            return true;
        }
        p=q;
        return false;
    }

    void objects(const Input &in,const Arena &area) {
        std::array<Object,items> replacement{};
        int count=in.items && in.itemCount>0 && in.itemCount<=items ? in.itemCount : 0;
        for (int i=0;i<count;++i) {
            auto q=in.items[i];
            if (!q.key || q.kind<SCLiveBedItem || q.kind>SCLiveBoxItem ||
                !(q.size>=8 && q.size<=2000) || !finitePoint(q.anchor)) continue;
            bool duplicate=false;
            for (int k=0;k<i;++k) if (replacement[k].source.key==q.key) duplicate=true;
            if (duplicate) continue;
            Object &o=replacement[i];
            for (auto &old:prop) if (old.source.key==q.key && old.source.ledge==q.ledge &&
                    old.source.kind==q.kind && length(old.source.anchor-q.anchor)<.001) {
                o=old;
                break;
            }
            bool placed=o.source.key && o.shown;
            o.source=q;
            o.size=q.size;
            if (!placed) {
                o.p=q.anchor;
                if (auto w=area.find(q.ledge)) {
                    Point pinned{q.anchor.x,w->box.top};
                    if (area.clear(w,pinned,o.size)) {
                        o.p=pinned;
                        o.support.place(w,o.p);
                    }
                }
                if (q.ledge && !o.support.key) o.falling=true;
            }
            if (o.support.key) {
                auto w=area.find(o.support.key);
                Point pinned=w ? o.support.at(*w) : o.p;
                if (area.clear(w,pinned,o.size) && length(o.p-pinned)<o.size*2.7)
                    o.p=pinned;
                else {
                    o.support={};
                    o.falling=true;
                    o.speed={};
                }
            }
            int screen=area.screen(o.p,o.size);
            o.shown=screen>=0;
            if (o.shown) {
                Rect b=area.displays[screen];
                o.p.x=limit(o.p.x,b.left+.61*o.size,right(b)-.61*o.size);
                o.p.y=limit(o.p.y,b.top+.91*o.size,bottom(b)-.14*o.size);
            } else {
                o={};
            }
        }
        std::copy(replacement.begin(),replacement.end(),prop);
    }
    void advanceObjects(const Arena &area,double dt) {
        for (auto &o:prop) if (o.shown) {
            o.fade=std::min(1.,o.fade+dt*5.);
            if (o.falling) {
                o.angle=angle(o.angle+dt*(o.speed.x<0?-4.:4.));
                if (settle(area,o.p,o.speed,o.size,dt,o.support,o.source.ledge)) {
                    o.falling=false;
                    o.settling=.46;
                }
            } else if (o.settling>0) {
                o.settling=std::max(0.,o.settling-dt);
                o.angle*=std::exp(-12.*dt);
                if (!o.settling) o.angle=0;
            }
        }
    }

    void refresh(const Input &in,const Arena &area) {
        tracking=in.primary && finitePoint(in.primary->anchor);
        int count=in.pets && in.petCount>0 && in.petCount<=actors ? in.petCount : 0;
        for (int i=0;i<actors;++i) {
            auto q=i<count ? in.pets[i] : SCLivingPet{};
            auto &a=pet[i];
            bool enabled=q.key && q.size>=8 && q.size<=2000 && q.species>=0 && q.species<SCSpeciesCount;
            for (int k=0;k<i;++k) if (pet[k].key==q.key) enabled=false;
            if (!enabled || a.key!=q.key || a.species!=q.species) {
                if (i==0) gestures={};
                if (a.key) lose(i);
                a={};
                if (!enabled) continue;
                a.key=q.key;
                a.species=q.species;
            }
            a.personality=q.personality>=0 && q.personality<=SCLiveCurious ? q.personality : 0;
            a.size=q.size;
            if (a.present && area.screen(a.feet(),a.size)<0) {
                lose(i);
                continue;
            }
            if (!a.present) {
                Point p=!i && tracking ? in.primary->anchor : q.anchor;
                int n=area.screen(p,a.size);
                if (n<0) {
                    if (!i && tracking) continue;
                    n=area.first(a.size);
                    if (n<0) continue;
                    auto d=area.displays[n];
                    p={d.left+d.width*(.24+i*.24),bottom(d)-.32*a.size};
                }
                a.p=area.inset(p,n,a.size);
                a.present=true;
                a.wait=random(.78,2.8)*a.trait().pause;
                a.stride=random(0,1);
                a.clipTime=random(0,1);
                a.yaw=i==2?-1.1:1.1;
                for (int k=0;k<i;++k) if (pet[k].present && length(pet[k].p-a.p)<.68*a.size) {
                    auto zone=area.displays[n];
                    double dir=a.p.x<zone.left+zone.width*.5 ? 1 : -1;
                    a.p=area.inset(a.p+Point{dir*1.14*a.size,0},n,a.size);
                }
            }
            if (a.gestureDriven && (!(in.flags&SCLivePointerPlay) || (in.flags&SCLiveReduced) ||
                (in.held&buttons) || (in.pressed&buttons))) stop(i);
            if (a.event && !a.demo && !airborne(a.event) && a.event!=SCLivePet && a.event!=SCLiveLift &&
                (!(in.flags&SCLiveAutoEvents) || ((in.flags&SCLiveReduced) && !gentleAction(a.event)) ||
                 (followsPointer(a.event) && !(in.flags&SCLivePointerPlay)))) stop(i);
            if (a.support.key && !airborne(a.event)) {
                auto w=area.find(a.support.key);
                Point pinned=w ? a.support.at(*w) : a.p;
                if (!area.clear(w,pinned,a.size) || length(pinned-a.p)>a.size*2.7)
                    flight(i,SCLiveFall);
                else if (a.prop) {
                    // Preserve local contact motion (e.g. walking inside the
                    // tunnel) while carrying both actor and prop with a ledge.
                    auto delta=pinned-a.from;
                    a.p=a.p+delta;
                    a.center=a.center+delta;
                    a.from=pinned;
                } else a.p=pinned;
            }
            if (!i && tracking && !a.event && !a.returning && !a.support.key) {
                a.p=in.primary->anchor;
                a.velocity={};
                a.support={};
                if (std::isfinite(in.primaryYaw)) a.yaw=angle(in.primaryYaw);
                a.present=area.screen(a.p,a.size)>=0;
                a.fade=1;
            }
        }
    }

    bool seek(Body &a,const Arena &area,Point goal,double pace,double dt) {
        Point to{};
        if (!area.route(a.p,goal,a.size,to)) { a.velocity={}; return false; }
        // The original pointer follower can rest closer to the display
        // edge than a wandering guest. Complete those final centimeters
        // with the same velocity curve instead of snapping to its anchor.
        bool handoff=a.returning && area.screen(a.p)==area.screen(goal);
        if (handoff) to=goal;
        const auto delta=to-a.p;
        const double d=length(delta), speed=a.size*pace;
        // Arrival uses stopping distance; change direction continuously.
        double accel=a.size*(pace>3 ? 22 : 8);
        double want=std::min(speed,std::sqrt(2.*accel*d));
        Point desired=d>.001 ? delta*(want/d) : Point{};
        a.velocity=a.velocity+clipped(desired-a.velocity,accel*dt);
        Point step=a.velocity*dt;
        if (length(step)>d && d<.087*a.size) step=delta;
        Point next=a.p+step;
        if ((handoff && area.screen(next)==area.screen(goal)) || area.safe(next,a.size)) a.p=next;
        else {
            a.velocity={};
            int n=area.screen(a.p,a.size);
            if (n>=0) a.p=a.p+clipped(area.inset(a.p,n,a.size)-a.p,a.size*dt*4);
        }
        if (d>.045*a.size) a.face(std::atan2(delta.x,delta.y/.42),dt);
        if (length(a.velocity)>.05*a.size) {
            a.move=length(a.velocity)>1.73*a.size ? SCLiveRun : SCLiveWalk;
            a.stride=wrap(a.stride+length(step)/(a.size*(a.move==SCLiveRun?1.077:.43)));
        }
        if (length(goal-a.p)<(a.staging?.015:.028)*a.size) { a.velocity={}; return true; }
        return false;
    }
    bool chooseJump(int i,const Arena &area, int event=SCLiveJump, bool forced=false) {
        auto &a=pet[i];
        int n=area.screen(a.p,a.size);
        Point best{};
        double score=1.e10;
        const Window *win=nullptr;
        for (int j=0;j<area.windowsCount;++j) {
            const auto &w=area.windows[j];
            if (!w.key || (w.key==a.support.key && !onRail(event)) || !w.perch || !real(w.box) || w.box.width<.87*a.size) continue;
            for (double t:{.5,.28,.72,.12,.88}) {
                Point p{w.box.left+t*w.box.width,w.box.top};
                if (area.screen(p,a.size)!=n || !area.clear(&w,p,a.size)) continue;
                bool occupied=false;
                for (auto &b:pet)
                    if (&b!=&a && b.present && length((b.landing.key ? b.target : b.feet())-p)<.34*(a.size+b.size))
                        occupied=true;
                for (auto &o:prop)
                    if (o.shown && length(o.p-p)<.45*(a.size+o.size)) occupied=true;
                if (occupied) continue;
                double cost=length(a.p-p)/a.size;
                if (event==SCLiveBalance) {
                    // Start toward an end so even short windows have room for a walk.
                    if (std::abs(t-.5)<.18) continue;
                    double sign=t<.5?1.:-1.;
                    cost+=1.5*std::abs(.17-std::min(t,1.-t));
                    bool clear=true;
                    for (int k=1;k<=6;++k) {
                        Point probe{p.x+sign*std::min(2.*a.size,.42*w.box.width)*k/6.,p.y};
                        if (!area.clear(&w,probe,a.size)) {clear=false;break;}
                    }
                    if (!clear) continue;
                }
                if (cost<score && (onRail(event) || cost>.21)) { score=cost; best=p; win=&w; }
            }
        }
        if (!win) return false;
        if (event==SCLiveJump) jump(i,best,win);
        else {
            stop(i);
            a.event=event;
            a.lead=true;
            a.demo=forced;
            a.staging=true;
            a.returning=false;
            a.duration=event==SCLiveLedgePeek ? 3.5 : 4.2;
            a.side=best.x<win->box.left+.5*win->box.width ? 1.:-1.;
            a.support={};
            a.from=a.p;
            prepareLeap(a,best,win);
        }
        return true;
    }

    struct Wall {
        Point base,top;
        double height;
    };
    // Use only the surveyed, frontmost outer edge. Both sides are tested
    // independently, including when a window straddles two screens.
    bool measureWall(const Arena &area,const Window *w,int screen,double scale,
                     double sign,Wall &path) const {
        if (screen<0 || !w || !w->key || !w->perch || !real(w->box) || w->box.width<.88*scale) return false;
        const Rect box=w->box, bounds=area.displays[screen];
        const double x=sign>0 ? box.left : right(box);
        const double length=std::min({3.20*scale,box.height,bottom(bounds)-.23*scale-box.top});
        if (length<.72*scale) return false;
        Point top{x+.43*scale*sign,box.top};
        Point base{x-.42*scale*sign,box.top+length};
        if (area.screen(top)!=screen || area.screen(base)!=screen ||
            !area.clear(w,top,scale) || !area.safe(base,scale) ||
            (sign>0 ? x-bounds.left:right(bounds)-x)<1.12*scale) return false;
        const double left=x-(sign>0 ? 1.04 : .06)*scale;
        const double edge=x+(sign<0 ? 1.04 : .06)*scale;
        for (int j=0;j<area.windowsCount && area.windows+j!=w;++j) {
            auto r=area.windows[j].box;
            if (real(r) && r.left<edge && right(r)>left && r.top<base.y+.06*scale &&
                bottom(r)>box.top-.70*scale) return false;
        }
        path={base,top,length};
        return true;
    }
    bool startWall(int i,int event,bool forced,const Arena &area) {
        auto &a=pet[i];
        const int n=area.screen(a.p,a.size);
        const Window *chosen=nullptr;
        double best=1.e12,side=0.;
        Wall track{};
        for (int j=0;j<area.windowsCount;++j) {
            const auto &win=area.windows[j];
            for (double sign:{1.,-1.}) {
                Wall path;
                if (!measureWall(area,&win,n,a.size,sign,path)) continue;
                bool occupied=false;
                for (const auto &other:pet) {
                    if (&other==&a || !other.present) continue;
                    const Point there=other.landing.key ? other.target : other.feet();
                    if (other.wall==win.key || length(path.top-there)<.35*(a.size+other.size))
                        occupied=true;
                }
                for (const auto &prop:prop)
                    if (prop.shown && length(path.top-prop.p)<.36*(a.size+prop.size)) occupied=true;
                if (occupied) continue;
                const double score=length((event==SCLiveSlide?path.top:path.base)-a.p);
                if (score<best) {best=score;side=sign;track=path;chosen=&win;}
            }
        }
        if (!chosen) return false;
        stop(i);
        a.event=event;
        a.wall=chosen->key;
        a.side=side;
        a.demo=forced;
        a.duration=event==SCLiveClimb?3.4:3.25;
        a.lead=a.staging=true;
        a.returning=false;
        a.support={};
        a.from=a.p;
        a.center=track.top;
        a.wallDepth=track.height;
        if (event==SCLiveSlide) prepareLeap(a,track.top,chosen);
        return true;
    }
    void wallAct(int i,const Arena &area,double dt) {
        auto &a=pet[i];
        const Window *w=area.find(a.wall);
        const int n=area.screen(a.p,a.size);
        const double s=a.size;
        Wall path;
        const bool up=a.event==SCLiveClimb;
        if (!measureWall(area,w,n,s,a.side,path) || length(path.top-a.center)>s*2.7) {
            if (up && a.staging) stop(i);
            else {
                const Key wall=a.wall;
                flight(i,SCLiveFall);
                a.landing.key=wall;
            }
            return;
        }
        // A moving window carries a pet. Resizing its lower edge should
        // neither stretch a climb nor teleport a pet onto the shortened side.
        if (a.staging) a.wallDepth=path.height;
        else if (path.height<a.wallDepth) {
            const double reach=a.p.y-a.center.y;
            if (reach>path.height+.08*s) {
                const Key wall=a.wall;
                flight(i,SCLiveFall);
                a.landing.key=wall;
                return;
            }
            a.wallDepth=std::max(path.height,a.wallDepth-2.1*dt*s);
        }
        path.height=a.wallDepth;
        path.base.y=path.top.y+a.wallDepth;
        a.center=path.top;
        if (a.staging) {
            a.approach+=dt;
            if (up) {
                if (a.approach>(a.demo?18.:9.)) {stop(i);return;}
                if (!seek(a,area,path.base,3.5*a.trait().speed,dt)) return;
                a.p=path.base;
            } else {
                // Keep the exact near-corner offset when a window resizes.
                a.landing.place(w,path.top);
                if (!leap(i,area,a.approach,dt)) return;
                a.p=path.top;
                a.landing={};
                a.lift=0.;
            }
            a.staging=false;
            a.velocity={};
        }
        a.elapsed+=dt;
        const double t=a.t();
        Point q=path.base;
        if (up) {
            // Rising in four distinct pulls makes the alternating paw holds
            // read from across the screen. Only the last vault crosses the rim.
            double pulls=0.;
            for (int k=0;k<4;++k) pulls+=.25*ease(.16+.15*k,.31+.15*k,t);
            const double vault=ease(.76,.925,t);
            q.y-=pulls*(path.height-.45*s);
            q=q+(path.top-q)*vault;
            a.lift=std::min(.29*s*4*vault*(1.-vault),std::max(0.,q.y-area.displays[n].top-1.17*s));
        } else {
            const double tip=ease(.11,.25,t);
            const double slide=.21*ease(.25,.40,t)+.36*ease(.40,.61,t)+.43*ease(.61,.78,t);
            q.x=mix(path.top.x,path.base.x,tip);
            q.y=path.top.y+tip*.45*s+slide*(path.height-.45*s);
            a.lift=std::min(.14*s*4*tip*(1.-tip),std::max(0.,q.y-area.displays[n].top-1.17*s));
        }
        a.velocity=dt>0?(q-a.p)*(1./dt):Point{};
        a.p=q;
        a.move=SCLivePerch;
        a.face(a.side*(1.34-.96*ease(up?.89:.712,up?1.:.837,t)),dt);
        if (t>=1.) {
            if (up) {
                a.support.place(w,path.top);
                clear(i,false);
                a.wait=random(1.8,3.8);
            } else {
                clear(i);
                a.move=SCLiveRest;
            }
        }
    }
    bool available(int i,const Input &in,bool forced) const {
        const auto &a=pet[i];
        if (!a.present || i==grabbed || airborne(a.event)) return false;
        if (forced) return true;
        return a.free() && (i || !tracking ||
            (quiet>3.4*a.trait().pause && (in.primary->clip==SCIdle || in.primary->clip==SCSit)));
    }
    bool perform(Request r,const Arena &area,const Input &in,bool forced) {
        int i=r.actor, e=r.event;
        if (i<0 || i>=actors || e<1 || e>=SCLiveEventCount || !available(i,in,forced)) return false;
        auto &a=pet[i];
        int n=area.screen(a.p,a.size);
        if (n<0) return false;
        if (e==SCLiveDizzy && a.species!=SCSpeciesDog) return false;
        if (e==SCLiveKnock && a.species!=SCSpeciesCat) return false;
        if (followsPointer(e) && area.screen(in.pointer)!=n) return false;
        if (alongSide(e)) return startWall(i,e,forced,area);
        if (e==SCLiveJump || onRail(e)) return chooseJump(i,area,e,forced);
        if (e==SCLiveFall || e==SCLiveToss) {
            flight(i,e,e==SCLiveToss ? Point{2.2*a.size,-3.3*a.size} : Point{});
            return true;
        }
        int mate=-1;
        Point center=area.inset(a.p,n,a.size);
        double sign=1;
        if (pairEvent(e)) {
            double best=1.e9;
            for (int j=0;j<actors;++j) {
                if (i==j || (r.partner>=0 && r.partner!=j) || !available(j,in,forced)) continue;
                auto &b=pet[j];
                if (area.screen(b.p,b.size)!=n) continue;
                double d=length(b.p-a.p);
                if (d<best) {mate=j; best=d;}
            }
            if (mate<0) return false;
            auto &b=pet[mate];
            sign=a.p.x>b.p.x ? -1. : 1.;
            center=e==SCLiveCompete ? in.pointer : (a.p+b.p)*.5;
            if (!area.fits(n,std::max(a.size,b.size)*1.64)) return false;
            center=area.inset(center,n,std::max(a.size,b.size)*1.64);
        }
        if (e==SCLivePounce || e==SCLiveOrbit) {
            sign=a.p.x<in.pointer.x?1.:-1.;
            center=area.inset(in.pointer,n,a.size);
        }
        Object *toy=nullptr;
        if (involvesItem(e)) {
            double best=1.e9;
            for (auto &o:prop) {
                if (!o.shown || o.falling || (r.prop && o.source.key!=r.prop) ||
                    area.screen(o.p,a.size)!=n || reserved(o.source.key)) continue;
                if (e==SCLiveKnock ? !o.support.key : furnitureEvent[o.source.kind]!=e) continue;
                double d=length(a.p-o.p);
                if (d<best) {best=d; toy=&o;}
            }
            if (!toy) return false;
            center=toy->p;
            sign=a.p.x>center.x?-1:1;
            if (center.x-area.displays[n].left<1.5*a.size) sign=-1;
            if (right(area.displays[n])-center.x<1.5*a.size) sign=1;
        }
        if (e==SCLiveZoomies) {
            auto box=area.displays[n];
            int destination=n;
            double reach=0;
            for (int j=0;j<area.count;++j) {
                auto b=area.displays[j];
                Point goal{b.left+.5*b.width,b.top+.63*b.height}, via{};
                if (n!=j && area.route(a.p,goal,a.size,via) && length(a.p-goal)>reach) {
                    destination=j;
                    reach=length(a.p-goal);
                }
            }
            auto b=area.displays[destination];
            center=area.inset({b.left+(a.p.x<box.left+.5*box.width?.83:.17)*b.width,
                               b.top+.67*b.height},destination,a.size);
        }
        static constexpr double times[SCLiveEventCount]={
            0,1.45,1.8,1.95,.85,1.48,5.1,2.8,4.3,3.65,3.25,11.5,
            1.74,3.84,1.02,2.7,4.15,6.85,10.5,9.75,3.15,2.85,2.6,2.5,5.4,3.,4.6,3.5,4.2,2.65,4.2,3.4,3.25,4.8,2.8
        };
        const double span=times[e]*(forced ? 1. : random(.95,1.11));
        auto start=[&](int slot,int other,bool lead) {
            stop(slot);
            auto &b=pet[slot];
            b.event=e;
            b.lead=lead;
            b.partner=other;
            b.center=center;
            b.side=lead ? sign : -sign;
            b.demo=forced;
            b.duration=span;
            b.staging=mate>=0 || toy;
            b.from=e==SCLiveZoomies ? area.inset(b.p,n,b.size) : b.p;
            b.heading=b.yaw;
            if (e==SCLiveZoomies)
                b.duration=std::max(span,std::min(16.,length(center-b.from)/b.size/12.));
            b.target={};
            b.prop=toy ? toy->source.key : 0;
            b.returning=false;
            if (e!=SCLivePet && e!=SCLiveStartle) b.support={};
        };
        if (mate>=0 && a.partner==mate) stop(i);
        start(i,mate,true);
        if (mate>=0) start(mate,i,false);
        return true;
    }

    void wander(int i,const Input &in,const Arena &area,double dt) {
        auto &a=pet[i];
        if (!i && tracking) {
            if (a.support.key) {
                if ((a.wait-=dt)<0) hopDown(i);
                return;
            }
            if (a.returning) {
                Point goal=in.primary->anchor;
                int dst=area.screen(goal,a.size);
                Point via{};
                if (dst<0 || !area.route(a.p,goal,a.size,via)) { lose(i); return; }
                if (seek(a,area,goal,6.7,dt)) {
                    a.p=goal;
                    a.returning=false;
                }
            }
            if (!a.returning) {
                a.p=in.primary->anchor;
                a.move=SCLiveFollow;
            }
            return;
        }
        int n=area.screen(a.p,a.size);
        if (n<0) { lose(i); return; }
        // A free roommate watches the trick instead of wandering through
        // a climbing pet or between two noses. Never steer the pointer pet.
        if (!a.support.key && !(in.flags&SCLiveReduced)) {
            for (const auto &act:pet) {
                if (!act.present || !act.lead || area.screen(act.p)!=n ||
                    !(alongSide(act.event) || act.event==SCLiveBoop || act.event==SCLiveDuet)) continue;
                const auto box=area.displays[n];
                const bool wall=alongSide(act.event);
                const double edge=act.center.x-(wall?.85*act.side*act.size:0.);
                const double clearance=(wall?1.03:1.74)*std::max(a.size,act.size);
                const double left=box.left+.71*a.size, rightEdge=right(box)-.71*a.size;
                double sign=a.p.x<edge?-1.:1.;
                if ((sign<0 && edge-clearance<left) || (sign>0 && edge+clearance>rightEdge))
                    sign=edge-left>rightEdge-edge?-1.:1.;
                Point goal=area.inset({edge+sign*clearance,bottom(box)-.235*a.size},n,a.size);
                if (std::abs(a.p.x-edge)<clearance-.025*a.size &&
                    std::abs(goal.x-edge)>std::abs(a.p.x-edge)+.02*a.size) {
                    if (!seek(a,area,goal,2.05,dt)) return;
                }
                a.walking=false;
                a.velocity={};
                a.wait=std::max(a.wait,.36);
                a.face(limit((act.p.x-a.p.x)/a.size,-1.1,1.1),dt);
                return;
            }
        }
        if (a.walking) {
            Point via{};
            if (!area.route(a.p,a.target,a.size,via) ||
                seek(a,area,a.target,((in.flags&SCLiveReduced)?.73:1.12)*a.trait().speed,dt) || (a.wait-=dt)<0) {
                a.walking=false;
                a.velocity={};
                a.wait=random(1.4,4.3)*a.trait().pause;
            }
        } else if ((a.wait-=dt)<=0) {
            if (a.support.key) { hopDown(i); return; }
            auto b=area.displays[n];
            a.target=area.inset({b.left+b.width*random(.08,.92),b.top+b.height*random(.49,.94)},n,a.size);
            a.walking=true;
            a.wait=8.;
        } else if ((in.flags&SCLivePointerPlay) && area.screen(in.pointer)==n) {
            a.face(limit((in.pointer.x-a.p.x)/a.size,-1.27,1.27),dt);
        }
    }

    // A window can be moved or closed in mid-flight. A missing, abruptly
    // relocated or obscured landing surface always turns the jump into a fall.
    bool leap(int i,const Arena &area,double elapsed,double dt) {
        auto &a=pet[i];
        auto w=area.find(a.landing.key);
        Point goal=w ? a.landing.at(*w) : a.target;
        if (!area.clear(w,goal,a.size) || length(goal-a.target)>a.size*2.7) {
            flight(i,SCLiveFall);
            return false;
        }
        a.target=goal;
        double t=limit((elapsed-.116)/a.flight,0.,1.);
        Point q=a.from+(goal-a.from)*ease(0,1,t);
        int n=area.screen(q,a.size);
        if (n<0) {flight(i,SCLiveFall); return false;}
        auto safe=area.inset(q,n,a.size);
        // Keep the anticipation planted even when the primary starts at
        // the pointer's extreme edge, outside the guest's usual inset.
        q=q+(safe-q)*ease(0,.38,t);
        a.lift=std::min(4*a.height*t*(1.-t),std::max(0.,q.y-area.displays[n].top-1.16*a.size));
        a.velocity=dt>0 ? (q-a.p)*(1./dt) : Point{};
        a.p=q;
        a.move=SCLiveAir;
        a.face(goal.x<a.from.x ? -1.32 : 1.32,dt);
        return elapsed>=a.flight+.23;
    }

    void inAir(int i,const Arena &area,double dt) {
        auto &a=pet[i];
        a.elapsed+=dt;
        if (a.event==SCLiveJump) {
            if (leap(i,area,a.elapsed,dt)) {
                a.support=a.landing;
                a.p=a.target;
                a.lift=0;
                clear(i,false);
                a.move=SCLivePerch;
                a.wait=random(3.,6.);
            }
        } else {
            Point p=a.feet();
            int n=area.screen(p,a.size);
            if (n<0) { lose(i); return; }
            a.move=SCLiveAir;
            if (settle(area,p,a.velocity,a.size,dt,a.support,a.landing.key)) {
                a.p=p;
                a.lift=0;
                clear(i,!a.support.key);
                a.move=a.support.key ? SCLivePerch : SCLiveRest;
            } else {
                double floor=bottom(area.displays[n])-.23*a.size;
                a.p={p.x,floor};
                a.lift=std::max(0.,floor-p.y);
            }
        }
    }

    static double tagRoom(const Body &a,const Body &b) {
        // Low, forward-reaching bodies need more clearance when facing one
        // another. Keep the extra room during approach and both touches.
        auto reach=[](const Body &p) {
            return p.species==SCSpeciesOtter || p.species==SCSpeciesFerret ? .155 : 0.;
        };
        return reach(a)+reach(b);
    }
    bool approach(int i,const Arena &area,double dt) {
        auto &a=pet[i];
        auto *toy=item(a.prop);
        if (a.prop && (!toy || toy->falling)) {
            if (a.landing.key) flight(i,SCLiveFall);
            else stop(i);
            return false;
        }
        auto *mate=a.partner<0 ? nullptr : &pet[a.partner];
        double size=mate ? .5*(a.size+mate->size) : a.size;
        double space=a.event==SCLiveBoop?1.34 : a.event==SCLiveDuet?1.2 :
                     a.event==SCLiveHighFive?1.13 :
                     a.event==SCLiveLeapfrog?1.49 :
                     a.event==SCLiveGroom?.79 : a.event==SCLiveWrestle?.86 :
                     a.event==SCLiveSteal?.94 : a.event==SCLiveCompete?1.05 :
                     a.event==SCLiveChase?1.36:a.event==SCLiveTag && mate?1.10+tagRoom(a,*mate):.57;
        Point center=toy ? toy->p : a.center;
        if (a.landing.key) {
            a.approach+=dt;
            if (!leap(i,area,a.approach,dt)) return false;
            if (onRail(a.event)) {
                a.p=a.target;a.from=a.p;
                a.support=a.landing;
                a.center={a.support.fraction,0};
                a.staging=false;
                a.lift=0;
                a.move=SCLivePerch;
                a.velocity={};
                a.landing={};
                return true;
            }
            a.landing={};
        }
        auto move=[&](Body &b) {
            double inset=mate ? space*.5*size : a.event==SCLiveEat || a.event==SCLiveToy ||
                         a.event==SCLiveScratch || a.event==SCLiveKnock ? .54*(size+toy->size)*.58 :
                         a.event==SCLiveTunnel ? size*.82 : 0.;
            Point goal=center+Point{-inset*b.side,0};
            int n=area.screen(center,b.size);
            if (n<0) return false;
            goal=area.inset(goal,n,b.size);
            if (toy && toy->support.key && a.approach==0 && std::abs(goal.y-b.p.y)>.66*b.size) {
                if (auto w=area.find(toy->support.key); area.clear(w,goal,b.size)) {
                    prepareLeap(b,goal,w);
                    return false;
                }
            }
            if (length(goal-b.p)<.018*b.size) {
                b.velocity={};
                b.face(b.side*(a.event==SCLiveCuddle || nap(a.event)?.29:1.34),dt);
                return true;
            }
            return seek(b,area,goal,3.65*b.trait().speed,dt);
        };
        bool ready=move(a);
        if (mate) ready=move(*mate) && ready;
        a.approach+=dt;
        if (a.approach>(a.demo ? 18. : 8.)) {stop(i);return false;}
        if (!ready) return false;
        a.staging=false;
        a.from=a.p;
        a.center=center;
        if (mate) {mate->staging=false; mate->from=mate->p;}
        if (toy && toy->support.key) {
            auto w=area.find(toy->support.key);
            if (area.clear(w,a.p,a.size)) a.support.place(w,a.p);
        }
        return true;
    }
    // Two sprints with a pause at each end. The runner starts first, the
    // pursuer closes the gap and taps a shoulder, then their roles reverse.
    // Derive the stride from ground travel, including in a narrow room.
    void tag(Body &a,Body &b,const Arena &area,double t,double dt) {
        const int screen=area.screen(a.center,std::max(a.size,b.size));
        if (screen<0 || area.screen(a.p)!=screen || area.screen(b.p)!=screen) return;
        const auto rect=area.displays[screen];
        const double s=.5*(a.size+b.size), sign=a.side;
        const double gap=.55+.5*tagRoom(a,b);
        const double margin=(.81+gap)*std::max(a.size,b.size);
        const double radius=std::min(1.52*s,std::max(0.,rect.width*.5-margin));
        const double pad=std::min(rect.width*.5,radius+margin);
        const double mid=limit(a.center.x,rect.left+pad,right(rect)-pad);
        const double gather=ease(.0,.16,t);
        const double base=mix(a.center.x,mid,gather);
        auto run=[&](Body &p,bool first) {
            const double away=first ? ease(.146,.361,t) : ease(.094,.322,t);
            const double back=first ? ease(.453,.719,t) : ease(.502,.764,t);
            const double home=ease(.843,.985,t);
            const double offset=radius*(away-2*back+home);
            const double touch=(ease(.30,.37,t)-ease(.414,.466,t))+
                               (ease(.70,.774,t)-ease(.823,.876,t));
            const double distance=(gap-.095*touch)*s;
            const double x=base+sign*offset-p.side*distance;
            const Point goal=area.inset({x,a.center.y},screen,p.size);
            const Point step=clipped(goal-p.p,dt*p.size*5.5);
            p.p=p.p+step;
            p.velocity=dt>0 ? step*(1./dt):Point{};
            const double speed=length(p.velocity)/p.size;
            if (speed>.085) {
                p.move=speed>1.52 ? SCLiveRun:SCLiveWalk;
                p.stride=wrap(p.stride+length(step)/(p.size*(p.move==SCLiveRun?1.077:.43)));
            }
            const double turn=first ? ease(.398,.462,t)-ease(.665,.737,t)
                                    : ease(.038,.105,t)-ease(.262,.351,t)
                                      +ease(.803,.86,t)-ease(.924,.994,t);
            p.face(p.side*(1.32-2.75*turn),dt);
            const double u=limit((t-(first?.764:.365))/.078,0.,1.);
            p.lift=std::min(p.size*.117*4*u*(1-u),std::max(0.,p.p.y-rect.top-1.17*p.size));
        };
        run(a,true);
        run(b,false);
    }
    void act(int i,const Input &in,const Arena &area,double dt) {
        auto &a=pet[i];
        if (airborne(a.event)) {inAir(i,area,dt);return;}
        if (!a.lead || i==grabbed) return;
        if (alongSide(a.event)) {wallAct(i,area,dt);return;}
        if (followsPointer(a.event)) {
            int n=area.screen(a.p,a.size);
            if (n<0 || area.screen(in.pointer)!=n) {stop(i);return;}
            if (a.event==SCLiveCompete) {
                double space=std::max(a.size,pet[a.partner].size)*1.64;
                if (!area.fits(n,space)) {stop(i);return;}
                auto target=area.inset(in.pointer,n,space);
                a.center=a.center+clipped(target-a.center,a.size*dt*2.);
            }
        }
        if (a.staging && !approach(i,area,dt)) return;
        auto *mate=a.partner<0 ? nullptr : &pet[a.partner];
        auto *toy=item(a.prop);
        if (a.prop && (!toy || (toy->falling && a.event!=SCLiveKnock))) {
            if (toy && toy->falling) flight(i,SCLiveFall);
            else stop(i);
            return;
        }
        a.elapsed+=dt;
        if (mate) mate->elapsed=a.elapsed;
        const double t=a.t(),s=a.size;
        bool gentle=(in.flags&SCLiveReduced)!=0 && !a.demo;
        auto put=[&](Body &b,Point q) {
            int n=area.screen(b.p,b.size);
            if (n<0) return;
            Point goal=area.inset(q,n,b.size);
            Point move=clipped(goal-b.p,dt*b.size*4.);
            b.p=b.p+move;
            b.velocity=dt>0 ? move*(1./dt) : Point{};
        };
        auto hop=[&](Body &b,double fraction,double height) {
            int n=area.screen(b.p,b.size);
            if (n<0) return;
            const double rise=4*fraction*(1.-fraction)*height;
            b.lift=std::min(rise,std::max(0.,b.p.y-area.displays[n].top-1.165*b.size));
        };
        auto stride=[&](Body &b,bool run) {
            double d=length(b.velocity)*dt;
            if (d>.024*b.size*dt) {
                b.move=run?SCLiveRun:SCLiveWalk;
                b.stride=wrap(b.stride+d/((run?1.077:.43)*b.size));
            }
        };
        if (mate) {
            if (a.event==SCLiveDuet) {
                // A shared count keeps even a very small pet in lockstep.
                // The sign on the sway changes every other beat.
                double bounce=0,sway=0;
                for (int k=0;k<4;++k) {
                    double beat=.22+.20*k;
                    double u=limit((t-beat+.072)/.144,0.,1.);
                    bounce+=4*u*(1.-u);
                    sway+=(k%2 ? -1.:1.)*(ease(beat-.09,beat,t)-ease(beat,beat+.09,t));
                }
                for (auto *b:{&a,mate}) {
                    put(*b,b->from+Point{-.104*b->side*b->size*sway,0.});
                    hop(*b,.5,.198*bounce*b->size);
                    b->face(.24*b->side,dt);
                }
            } else if (a.event==SCLiveBoop) {
                double touch=ease(.18,.448,t)-ease(.472,.665,t);
                const double mean=.5*(a.size+mate->size);
                const double recoil=ease(.50,.69,t)-ease(.69,.90,t);
                for (auto *b:{&a,mate}) {
                    const Point goal=a.center+Point{-b->side*mean*(.67-.17*touch+.053*recoil),
                                                    .34*(b->size-mean)*touch};
                    put(*b,b->from+(goal-b->from)*ease(0.,.18,t));
                }
            } else if (a.event==SCLiveHighFive) {
                const double hit=ease(.28,.42,t)-ease(.44,.54,t)+ease(.56,.67,t)-ease(.69,.84,t);
                // The last approach step can stop up to .018 of a size short.
                // Ease both animals to a shared contact plane, independent of
                // their final step and of different companion scales.
                const double mean=.5*(a.size+mate->size);
                const double gather=ease(.01,.24,t);
                for (auto *b:{&a,mate}) {
                    const Point contact=a.center+Point{-b->side*(.565*mean-.065*b->size*hit),
                                                       .27*(b->size-mean)*hit};
                    put(*b,b->from+(contact-b->from)*gather);
                }
            } else if (a.event==SCLiveLeapfrog) {
                // Each partner jumps once. The lower animal ducks and runs
                // underneath, and turns to face the next approach.
                const int n=area.screen(a.center,s);
                if (n<0 || area.screen(a.p)!=n || area.screen(mate->p)!=n) {stop(i);return;}
                const auto &r=area.displays[n];
                const double larger=std::max(s,mate->size);
                const double floor=limit(a.center.y,r.top+2.13*larger,bottom(r)-.23*larger);
                const double back=ease(.16,.4,t)-ease(.60,.84,t);
                const double turn=ease(.405,.512,t)-ease(.844,.964,t);
                for (auto *b:{&a,mate}) {
                    Point other=b->lead?mate->from:a.from;
                    Point q=b->from+(other-b->from)*back;
                    q.y=mix(q.y,floor,ease(0,.17,t));
                    put(*b,q);
                    const double u=limit((t-(b->lead?.16:.60))/.24,0.,1.);
                    hop(*b,u,larger*.92);
                    b->face(b->side*1.33*(1.-2.*turn),dt);
                }
            } else if (a.event==SCLiveTag) {
                tag(a,*mate,area,t,dt);
            } else if (a.event==SCLiveChase) {
                auto aim=[&](double u) {
                    return a.center+Point{std::sin(u)*s*1.81,std::sin(2*u)*s*.60};
                };
                double u=2*tau*t-(a.side>0?1.20:-1.20);
                auto follow=[&](Body &b,double phase) {
                    int n=area.screen(b.p,b.size);
                    if (n>=0) seek(b,area,area.inset(aim(phase),n,b.size),3.5,dt);
                };
                follow(a,u);
                follow(*mate,u+.84*a.side);
            } else if (a.event==SCLiveWrestle) {
                double surge=0;
                for (double beat:{.28,.46,.68}) {
                    double x=limit(1-std::abs(t-beat)*13.,0.,1.);
                    surge+=x*x*(3.-2.*x);
                }
                auto lunge=[&](Body &b) {
                    put(b,b.from+Point{.063*b.side*s*surge,0});
                    b.lift=.065*s*surge;
                };
                lunge(a); lunge(*mate);
            } else if (a.event==SCLiveSteal) {
                double grab=ease(.23,.54,t)-ease(.54,.76,t);
                put(a,a.from+Point{a.side*s*(.14*grab-.26*ease(.57,.78,t)),0});
            } else if (a.event==SCLiveCompete) {
                double swing=std::sin(tau*t*2)*s*.105;
                double gap=.2625*(a.size+mate->size);
                put(a,a.center+Point{-a.side*gap,swing});
                put(*mate,a.center+Point{a.side*gap,-swing});
            }
            if (a.event!=SCLiveChase && a.event!=SCLiveTag && a.event!=SCLiveLeapfrog && a.event!=SCLiveDuet)
                for (auto *b:{&a,mate}) b->face(b->side*(a.event==SCLiveCuddle || nap(a.event)?.29:1.34),dt);
        } else if (toy) {
            if (a.event==SCLiveKnock) {
                if (t>=.47 && t-dt/a.duration<.47) {
                    toy->support={};
                    toy->falling=true;
                    toy->speed={a.side*s*2.25,-s*1.55};
                }
            } else if (a.event==SCLiveTunnel) {
                double progress=ease(.08,.92,t);
                put(a,toy->p+Point{a.side*s*.82*(2*progress-1),0});
                a.opacity=1-ease(.18,.41,t)+ease(.58,.79,t);
                a.move=SCLiveWalk;
                a.stride=wrap(a.stride+length(a.velocity)*dt/(s*.43));
            } else {
                Point q=a.from+(toy->p-a.center);
                if (a.event==SCLiveBoxNap) q.y+=.069*toy->size*ease(.1,.36,t)*(1.-ease(.81,1.,t));
                if (a.event==SCLiveBed) q.y-=.085*toy->size*ease(.1,.36,t)*(1.-ease(.81,1.,t));
                put(a,q);
            }
            a.face(a.side*(nap(a.event)?.28:1.34),dt);
        } else if (onRail(a.event)) {
            const Window *rail=area.find(a.support.key);
            if (!rail) {flight(i,SCLiveFall);return;}
            const double walk=ease(.115,.53,t)*.53+ease(.603,.84,t)*.47;
            double range=std::min(2.*s,.42*rail->box.width);
            double fraction=a.center.x+(a.event==SCLiveBalance?a.side*range*walk/rail->box.width:0.);
            Point next{rail->box.left+fraction*rail->box.width,rail->box.top};
            if (!area.clear(rail,next,s)) {flight(i,SCLiveFall);return;}
            a.velocity=dt>0?(next-a.p)*(1./dt):Point{};
            a.support.place(rail,next);
            a.p=next;
            a.move=SCLivePerch;
            if (a.event==SCLiveBalance) {
                stride(a,false);
                a.face(a.side*(1.19-.87*ease(.75,.95,t)),dt);
            } else a.face(a.side*(.25+.27*std::sin(tau*t)),dt);
        } else if (a.event==SCLivePounce) {
            // Track the pointer while crouching. Commit to one landing point
            // on takeoff so a last-second mouse movement cannot drag the pet.
            const int n=area.screen(a.p,s);
            if (t<.34) {
                a.center=area.inset(in.pointer,n,s);
                if (std::abs(a.center.x-a.p.x)>.15*s) a.side=a.center.x>a.p.x?1.:-1.;
                put(a,a.from+Point{-.42*a.side*s*ease(.03,.30,t),0});
                a.target=a.p+clipped(a.center-a.p,2.05*s);
            } else {
                if (t-dt/a.duration<.34) a.from=a.p;
                const double u=limit((t-.34)/.26,0.,1.);
                put(a,a.from+(a.target-a.from)*ease(0.,1.,u));
                hop(a,u,.39*s);
            }
            a.face(a.side*(1.20-.96*ease(.64,.95,t)),dt);
        } else if (a.event==SCLiveOrbit) {
            const int n=area.screen(a.p,s);
            const Rect r=area.displays[n];
            const double rx=std::min(.91*s,(r.width-1.39*s)*.45);
            const double ry=std::min(.41*s,(r.height-1.41*s)*.45);
            const Point goal{limit(in.pointer.x,r.left+.69*s+rx,right(r)-.69*s-rx),
                             limit(in.pointer.y,r.top+1.17*s+ry,bottom(r)-.23*s-ry)};
            a.center=a.center+clipped(goal-a.center,dt*s*1.85);
            double u=limit((t-.088)/.795,0.,1.);
            // Short acceleration and braking arcs leave most of each lap at
            // a constant speed and keep the paws in time with displacement.
            constexpr double ramp=.12;
            double laps=(u<ramp ? u*u/(2*ramp) : u>1-ramp ? 1-ramp-(1-u)*(1-u)/(2*ramp) : u-ramp*.5)/(1-ramp);
            double phase=2*tau*laps;
            Point target=a.center+Point{-a.side*rx*std::cos(phase),ry*std::sin(phase)};
            put(a,target);
            stride(a,length(a.velocity)>1.76*s);
            if (t<.89) a.face(std::atan2(a.side*rx*std::sin(phase),ry*std::cos(phase)),dt);
            else a.face(a.side*.74,dt);
            hop(a,limit((t-(t<.45?.22:.60))/.1,0.,1.),s*.14);
        } else if (a.event==SCLiveDizzy) {
            double w=tau*3*ease(.03,.68,t);
            a.yaw=angle(a.heading+w);
            if (t<.69) {
                put(a,a.from+Point{.21*s*(1-std::cos(w)),.086*s*std::sin(w)});
                a.move=SCLiveRun;
                a.stride=wrap(w/tau*2);
            }
        } else if (a.event==SCLiveStartle) {
            double jump=limit((t-.12)/.53,0.,1.);
            a.lift=(gentle?.05:.21)*s*4*jump*(1-jump);
        } else if (a.event==SCLiveMimic) {
            auto delta=clipped(motion*(dt*.42),s*.72);
            a.target=clipped(a.target+delta,s*1.65);
            int n=area.screen(a.p,a.size);
            if (n>=0) seek(a,area,area.inset(a.from+a.target,n,a.size),2.1,dt);
            a.face(limit((in.pointer.x-a.p.x)/s,-1.3,1.3),dt);
        } else if (a.event==SCLiveZoomies) {
            Point via{};
            if (!area.route(a.p,a.center,s,via)) {stop(i);return;}
            double stretch=limit(length(a.center-a.from)/s/(5.1*a.duration),1.,2.8);
            double speed=gentle ? 1.3 : stretch*(4.9+2.4*std::sin(pi*t));
            if (seek(a,area,a.center,speed,dt)) {
                std::swap(a.center,a.from);
            }
        } else if (a.event==SCLiveLift) {
            a.move=SCLiveHeld;
            a.lift=.30*s*std::sin(pi*t);
        }
        if (t>=1.) {
            if (onRail(a.event)) {
                clear(i,false);
                a.wait=random(1.2,2.3);
                return;
            }
            if (auto w=area.find(a.support.key); w && a.prop) {
                if (area.clear(w,a.p,a.size)) a.support.place(w,a.p);
                else a.support={};
            }
            stop(i);
        }
    }

    void controls(const Input &in,const Arena &area,double dt) {
        const bool valid=finitePoint(in.pointer) && area.screen(in.pointer)>=0;
        const bool enabled=(in.flags&SCLiveInteract) && in.button && (in.button&buttons) &&
                           !(in.button&(in.button-1));
        bool down=enabled && (in.held&in.button);
        bool hit=enabled && ((in.pressed | (running ? in.held&~latch : 0))&in.button);
        const auto delta=valid && running && finitePoint(pointer) ? in.pointer-pointer : Point{};
        motion=dt>0 ? motion+(delta*(1./dt)-motion)*(-std::expm1(-18*dt)) : Point{};
        quiet=length(delta)>.1 || (in.pressed&buttons) || (in.held&buttons) ? 0 : quiet+dt;
        latch=in.held;
        if (grabbed>=0 && (!down || !valid)) {
            int i=grabbed;
            grabbed=-1;
            if (pet[i].event==SCLiveLift) {
                const bool toss=enabled && valid && !(in.flags&SCLiveReduced) && length(motion)>pet[i].size*.98;
                Point v=toss ? clipped(motion,5.5*pet[i].size) : Point{};
                if (toss && std::abs(v.y)<.28*std::abs(v.x)) v.y=-.42*std::abs(v.x);
                flight(i,toss ? SCLiveToss : SCLiveFall,v);
            }
        }
        if (valid && hit && grabbed<0) {
            int best=-1;
            double score=1.;
            for (int i=0;i<actors;++i) {
                auto &a=pet[i];
                if (!a.present || a.opacity<.25 || a.fade<.15) continue;
                Point d=(in.pointer-a.feet())*(1./a.size);
                double cost=std::hypot(d.x/.55,(d.y+.37)/.49);
                if (cost<=score) {best=i; score=cost;}
            }
            if (best>=0) {
                auto &a=pet[best];
                stop(best);
                a.event=SCLivePet;
                a.lead=true;
                a.duration=1.45;
                a.returning=false;
                a.side=in.pointer.x<a.p.x ? -1 : 1;
                if (down) {
                    grabbed=best;
                    offset=a.p-in.pointer;
                    grabAge=0;
                    motion={};
                }
            }
        }
        if (grabbed>=0) {
            auto &a=pet[grabbed];
            grabAge+=dt;
            if (a.event==SCLivePet) {
                a.elapsed=grabAge;
                if (grabAge>.36 || (grabAge>.06 && length(a.p-in.pointer-offset)>.11*a.size)) {
                    a.event=SCLiveLift;
                    a.support={};
                    a.elapsed=0;
                    a.duration=.45;
                }
            }
            if (a.event==SCLiveLift) {
                a.elapsed=std::min(a.duration*.55,a.elapsed+dt);
                double raise=a.size*.12*ease(0,.55,a.t());
                Point goal=in.pointer+offset-Point{0,raise};
                int n=area.screen(in.pointer,a.size);
                Point via{};
                if (n<0 || !area.route(a.feet(),area.inset(goal,n,a.size),a.size,via)) {
                    flight(grabbed,SCLiveFall);
                } else {
                    Point p=a.feet();
                    auto d=clipped(via-p,dt*a.size*24.);
                    if (area.safe(p+d,a.size)) p=p+d;
                    a.velocity=dt>0 ? d*(1./dt) : Point{};
                    a.p=p+Point{0,raise};
                    a.lift=raise;
                    a.face(limit(a.velocity.x/(a.size*12),-1.,1.),dt);
                }
            }
        }
        auto &a=pet[0];
        if (tracking && a.present && !a.demo && !quiet && grabbed!=0 && !airborne(a.event) &&
            a.event!=SCLivePet && a.event!=SCLiveMimic && a.event!=SCLiveCompete &&
            (a.event || a.support.key)) stop(0);
    }

    void watch(const Input &in,const Arena &area) {
        int count=in.windows && in.windowCount>0 && in.windowCount<=SCLiveWindowLimit ? in.windowCount : 0;
        if (known && (in.flags&SCLiveAutoEvents) && !(in.flags&SCLiveReduced)) {
            for (int j=0;j<count;++j) {
                auto w=in.windows[j];
                if (!w.key || !real(w.box) ||
                    std::find(survey,survey+surveyCount,w.key)!=survey+surveyCount) continue;
                for (int i=0;i<actors;++i) {
                    auto &a=pet[i];
                    Point nearest{limit(a.p.x,w.box.left,right(w.box)),limit(a.p.y,w.box.top,bottom(w.box))};
                    if (available(i,in,false) && length(nearest-a.p)<1.1*a.size &&
                        random(0,1)<(a.personality==SCLiveShy?.83:.32) &&
                        perform({SCLiveStartle,i},area,in,false)) {
                        a.side=w.box.left+.5*w.box.width<a.p.x ? -1 : 1;
                        break;
                    }
                }
                break;
            }
        }
        known=true;
        surveyCount=count;
        for (int j=0;j<surveyCount;++j) survey[j]=in.windows[j].key;
    }

    bool gesture(const Input &in,const Arena &area,double dt) {
        const int screen=area.screen(in.pointer);
        if (!running || screen<0 || grabbed>=0 || !(in.flags&SCLivePointerPlay) ||
            (in.flags&SCLiveReduced) || (in.held&buttons) || (in.pressed&buttons) || dt>.18 ||
            !pet[0].present || area.screen(pet[0].p)!=screen) {
            gestures.count=0;
            return false;
        }
        auto &a=pet[0];
        if (a.event || a.returning || a.support.key || (tracking && (in.primary->opacity<.75 ||
           (in.primary->clip!=SCWalk && in.primary->clip!=SCRun && in.primary->clip!=SCIdle &&
            in.primary->clip!=SCTrot && in.primary->clip!=SCCanter && in.primary->clip!=SCSit &&
            in.primary->clip!=SCWake && in.primary->clip!=SCPurr && in.primary->clip!=SCTiptoe)))) {
            gestures.count=0;
            return false;
        }
        const int e=gestures.feed(in.pointer,screen,in.now,a.size);
        if (!e || !perform({e,0},area,in,true)) return false;
        gestures.count=0;
        a.gestureDriven=true;
        gestures.ready=in.now+6.;
        return true;
    }
    void surprise(const Input &in,const Arena &area,double dt) {
        if (!(in.flags&(SCLivePerches|SCLiveAutoEvents)) || (next-=dt)>0) return;
        bool gentle=in.flags&SCLiveReduced;
        int start=pick(actors);
        next=random(1.4,2.7);
        for (int j=0;j<actors;++j) {
            int i=(j+start)%actors;
            if (!available(i,in,false)) continue;
            auto &a=pet[i];
            auto attempt=[&](int e,Key key=0) {
                if (!perform({e,i,-1,key},area,in,false)) return false;
                next=random(5.6,10.8)/a.trait().restless;
                return true;
            };
            if (!gentle && (in.flags&SCLivePerches) && area.windowsCount &&
                (!(in.flags&SCLiveAutoEvents) || random(0,1)<.28)) {
                if (in.flags&SCLiveAutoEvents) {
                    constexpr int ledge[]={SCLiveBalance,SCLiveLedgePeek,SCLiveClimb,SCLiveSlide,SCLiveJump};
                    if (attempt(ledge[pick(5)])) return;
                }
                if (attempt(SCLiveJump)) return;
            }
            if (!(in.flags&SCLiveAutoEvents)) continue;
            const auto &h=habit[i];
            if (h.pet==a.key) {
                // Always use the actual piece, wherever its owner moved it.
                // perform() also rejects occupied, falling and off-screen props.
                if (auto *o=item(h.favorite); o && (!gentle || o->source.kind!=SCLiveTunnelItem)
                    && random(0,1)<.46 && attempt(furnitureEvent[o->source.kind],h.favorite)) return;
                int mode=h.routine;
                if (mode==SCLiveAdaptive && h.hour>=0 && h.hour<=23) {
                    if (h.hour>=5 && h.hour<11 && random(0,1)<.29 && attempt(SCLiveEat)) return;
                    mode=h.hour<5 || h.hour>=22 ? SCLiveCozy : h.hour>=17 ? SCLiveSocial : SCLivePlayful;
                }
                if (mode!=SCLiveClassic && random(0,1)<.66) {
                    if (mode==SCLiveCozy) {
                        if (random(0,1)<a.trait().friendly && attempt(SCLiveSleepTogether)) return;
                        const bool box=pick(2);
                        if (attempt(box?SCLiveBoxNap:SCLiveBed) || attempt(box?SCLiveBed:SCLiveBoxNap)
                            || attempt(SCLiveCuddle) || attempt(SCLiveEat)) return;
                    } else if (mode==SCLiveSocial) {
                        constexpr int shared[]={SCLiveCuddle,SCLiveGroom,SCLiveSleepTogether,SCLiveBoop,
                                                SCLiveTag,SCLiveChase,SCLiveWrestle,SCLiveSteal,SCLiveHighFive,SCLiveLeapfrog,SCLiveDuet};
                        if (attempt(shared[pick(gentle?4:11)])) return;
                    } else if (mode==SCLivePlayful && !gentle) {
                        if (random(0,1)<.42+.38*a.trait().friendly && attempt(SCLiveTag)) return;
                        const bool tunnel=pick(2);
                        if (attempt(tunnel?SCLiveTunnel:SCLiveToy) || attempt(tunnel?SCLiveToy:SCLiveTunnel)
                            || attempt(SCLiveChase) || attempt(SCLiveZoomies)) return;
                    }
                }
            }
            if (random(0,1)<a.trait().friendly) {
                constexpr int social[]={SCLiveCuddle,SCLiveGroom,SCLiveSleepTogether,SCLiveBoop,
                                        SCLiveChase,SCLiveWrestle,SCLiveSteal,SCLiveHighFive,SCLiveLeapfrog,SCLiveDuet};
                if (attempt(social[pick(gentle ? 4 : 10)])) return;
            }
            if (!gentle && random(0,1)<.19) {
                if (a.species==SCSpeciesCat && attempt(SCLiveKnock)) return;
                if (a.species==SCSpeciesDog && attempt(SCLiveDizzy)) return;
            }
            if (!gentle && (in.flags&SCLivePointerPlay) && random(0,1)<.17 &&
                attempt(pick(2) ? SCLiveMimic : SCLiveCompete)) return;
            int first=pick(items);
            for (int k=0;k<items;++k) {
                auto &o=prop[(first+k)%items];
                if (o.shown && (!gentle || o.source.kind!=SCLiveTunnelItem) &&
                    attempt(furnitureEvent[o.source.kind],o.source.key)) return;
            }
            if (!gentle && random(0,1)<.14 && attempt(SCLiveZoomies)) return;
        }
    }

    void animate(Body &a,double dt) {
        const int e=a.staging ? 0 : a.event;
        const double t=a.t();
        int clip=a.move==SCLiveRun ? SCRun : a.move==SCLiveWalk ? SCWalk : SCIdle;
        if (nap(e)) clip=t<.14 ? SCLower : t<.31 ? SCLie : t<.84 ? SCSleep : SCWake;
        else switch (e) {
            case SCLivePet: clip=SCPurr; break;
            case SCLiveCuddle: clip=SCSit; break;
            case SCLiveGroom: clip=a.lead ? SCGroom : SCSit; break;
            case SCLiveKnock: clip=a.side>0 ? SCLeft : SCRight; break;
            case SCLiveScratch: clip=SCKnead; break;
            case SCLiveEat: clip=SCEat; break;
            case SCLiveDizzy: clip=t<.69 ? SCRun : SCWobble; break;
        }
        if (a.clip!=clip) {
            a.clip=clip;
            a.clipTime=0;
        }
        if (clip==SCRun || clip==SCWalk) a.clipTime=a.stride;
        else if (clip==SCLower) a.clipTime=t/.14;
        else if (clip==SCLie) a.clipTime=(t-.14)/.17;
        else if (clip==SCWake) a.clipTime=(t-.84)/.16;
        else if (clip==SCWobble) a.clipTime=(t-.69)/.31;
        else if (clip==SCLeft || clip==SCRight || clip==SCPurr || clip==SCGroom || clip==SCEat)
            a.clipTime=t;
        else a.clipTime=wrap(a.clipTime+dt/std::max(.01,sc_clip(clip).seconds));
        a.fade=std::min(1.,a.fade+dt*5.);
    }

    double step(const Input &in,SCLivingActor *out,SCLivingProp *props) {
        // A short hand-off (text entry, a menu or loading) hides all output.
        // Keep roaming pets in the same spot and revalidate their support on
        // the first fresh survey. Do not carry drag velocity across a pause.
        if (in.paused) {
            if (tracking && pet[0].present) lose(0);
            if (grabbed>=0) {
                int who=grabbed;
                if (pet[who].event==SCLiveLift) flight(who,SCLiveFall);
                else stop(who);
            }
            known=running=false;
            request={};motion={};quiet=0;latch=in.held;
            return .25;
        }
        Arena area(in);
        if (!area.count || !std::isfinite(in.now)) {
            if (running) for (int i=0;i<actors;++i) if (pet[i].present) lose(i);
            known=running=false;
            request={};
            motion={};
            quiet=0;
            latch=in.held;
            return .25;
        }
        double dt=running ? limit(in.now-last,0.,.20) : 0.;
        last=in.now;
        objects(in,area);
        refresh(in,area);
        controls(in,area,dt);
        watch(in,area);
        if (request.event) {
            gestures.count=0;
            perform(request,area,in,true);
            request={};
        } else if (!gesture(in,area,dt)) surprise(in,area,dt);
        pointer=in.pointer;
        running=true;
        int steps=std::max(1,int(std::ceil(dt*90.)));
        for (int piece=0;piece<steps;++piece) {
            double d=dt/steps;
            advanceObjects(area,d);
            for (int i=0;i<actors;++i) {
                auto &a=pet[i];
                if (!a.present) continue;
                a.cooldown=std::max(0.,a.cooldown-d);
                a.move=grabbed==i && a.event==SCLiveLift ? SCLiveHeld :
                       a.support.key ? SCLivePerch : SCLiveRest;
                if (!a.event) wander(i,in,area,d);
            }
            for (int i=0;i<actors;++i) if (pet[i].present && pet[i].lead)
                act(i,in,area,d);
            for (auto &a:pet) if (a.present) animate(a,d);
        }
        double sleep=.12;
        for (int i=0;i<actors;++i) {
            auto &a=pet[i];
            if (!a.present || area.screen(a.feet(),a.size)<0) continue;
            bool driven=i || !tracking || a.event || a.returning || a.support.key;
            auto &f=out[i];
            f.visible=1;
            f.driven=driven;
            f.anchor=a.feet();
            f.ground=a.p;
            f.velocity=a.velocity;
            f.lift=a.lift;
            f.size=a.size;
            f.yaw=a.yaw;
            f.clip=driven ? a.clip : in.primary->clip;
            f.phase=driven ? limit(a.clipTime,0,1) : in.primary->phase;
            f.opacity=driven ? a.fade*limit(a.opacity,0,1) : in.primary->opacity;
            f.move=a.move;
            f.ledge=a.wall && !a.staging ? a.wall : a.support.key;
            bool leaping=a.staging && a.landing.key;
            f.event=leaping ? SCLiveJump : (a.staging ? 0 : a.event);
            f.eventPhase=leaping ? limit(a.approach/(a.flight+.23),0.,1.) : (a.staging ? 0. : a.t());
            f.side=a.side;
            f.partner=a.partner;
            f.prop=leaping ? 0 : a.prop;
            f.species=a.species;
            f.personality=a.personality;
            f.lead=a.lead ? 1 : 0;
            if (driven) sleep=std::min(sleep,a.event || a.walking || a.returning || a.fade<1 ? 1./60 : 1./24);
            else if (in.primary->nextTick>0) sleep=std::min(sleep,in.primary->nextTick);
        }
        for (int j=0;j<items;++j) {
            auto &o=prop[j];
            if (!o.shown) continue;
            auto &f=props[j];
            f.visible=1;
            f.key=o.source.key;
            f.ledge=o.support.key;
            f.anchor=o.p;
            f.size=o.size;
            f.angle=o.angle;
            f.opacity=o.fade;
            f.kind=o.source.kind;
            f.tint=o.source.tint;
            f.actor=-1;
            for (int i=0;i<actors;++i) if (out[i].visible && out[i].event && out[i].prop==f.key) {
                f.actor=i;
                f.phase=out[i].eventPhase;
            }
            if (o.falling || o.settling || o.fade<1.) sleep=1./60;
            f.falling=o.falling;
        }
        return sleep;
    }
};

extern "C" {
SCLivingWorld *sc_living_new(uint64_t seed) { return new(std::nothrow) SCLivingWorld(seed); }
void sc_living_free(SCLivingWorld *w) { delete w; }
void sc_living_reset(SCLivingWorld *w) { if (w) *w=SCLivingWorld(w->seed); }
void sc_living_habit(SCLivingWorld *w,int32_t slot,uintptr_t petKey,uintptr_t favorite,
                     int32_t routine,int32_t hour) {
    if (!w || slot<0 || slot>=actors) return;
    if (routine<SCLiveAdaptive || routine>SCLiveClassic) routine=SCLiveClassic;
    if (hour<0 || hour>23) hour=-1;
    w->habit[slot]={petKey,favorite,routine,hour};
}
void sc_living_force(SCLivingWorld *w,int32_t event,int32_t actor,int32_t partner,uintptr_t prop) {
    if (w) w->request={event,actor,partner,prop};
}
double sc_living_step(SCLivingWorld *w,const SCLivingInput *in,SCLivingActor *actorsOut,SCLivingProp *propsOut) {
    SCLivingActor emptyActor{};
    emptyActor.partner=-1;
    SCLivingProp emptyProp{};
    emptyProp.actor=-1;
    if (actorsOut) std::fill_n(actorsOut,actors,emptyActor);
    if (propsOut) std::fill_n(propsOut,items,emptyProp);
    return w && in && actorsOut && propsOut ? w->step(*in,actorsOut,propsOut) : .25;
}
}
