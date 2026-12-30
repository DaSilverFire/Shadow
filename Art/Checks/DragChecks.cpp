// Link with ShadowCore and pass Assets/Cats/*.cat. Synthetic input only.
#include "Model.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
#include <cstdint>

namespace {
using shadow::V3;
static_assert(SCDragCount>0);
int frames=0, meshes=0, drag=-1, step=0;
std::uint64_t checks=0;
double maxShift=0, maxJump=0, maxMoving=0, minArm=100, maxArm=0, maxWrist=0, maxAnchor=0;
const char *route="filters";
double edge=1, contact=0, closest=0, settled=0, separation=100;
const char *name="";
void check(bool ok,const char *why) {
    ++checks;
    if (ok) return;
    std::fprintf(stderr,"DragChecks: %s, %s, style %d, tick %d: %s\n",name,route,drag,step,why);
    std::exit(1);
}
double gap(SCPoint a,SCPoint b) { return std::hypot(a.x-b.x,a.y-b.y); }
V3 transform(const SCPortrait &p,int joint,V3 q) {
    const auto *m=p.skin[joint];
    auto row=[&](int i) { return m[i]*q.x+m[i+1]*q.y+m[i+2]*q.z+m[i+3]; };
    return {row(0),row(4),row(8)};
}
struct Camera {
    const SCPortrait &p;
    const double c=std::cos(p.yaw),s=std::sin(p.yaw),up=std::cos(p.elevation),back=std::sin(p.elevation);
    SCPoint screen(V3 q) const {
        return {p.anchor.x+p.span*(c*q.x-s*q.y),p.anchor.y-p.span*((s*q.x+c*q.y)*back+up*q.z)};
    }
};

// Whole-mesh coverage on every sample. Each vertex is a convex combination
// of its joint projections. A rest-space box per joint bounds those projections.
// For any box that could approach the current worst margin, evaluate every
// affected vertex with the actual four weights, including the other joints.
struct Bounds {
    struct Group {
        V3 lo{1e6,1e6,1e6},hi{-1e6,-1e6,-1e6};
        std::vector<int> indices;
    };
    const SCModel &m;
    std::array<Group,SCBoneLimit> groups{};
    explicit Bounds(const SCModel &model) : m(model) {
        for (int i=0;i<m.mesh.vertexCount;++i) {
            const auto &v=m.mesh.vertices[i];
            int sum=0;
            const double x=v.position[0],y=v.position[1],z=v.position[2];
            for (int j=0;j<4;++j) if (v.weights[j]) {
                sum+=v.weights[j];
                check(v.bones[j]<m.mesh.boneCount,"unbound skin");
                auto &g=groups[v.bones[j]];
                g.lo={std::min(g.lo.x,x),std::min(g.lo.y,y),std::min(g.lo.z,z)};
                g.hi={std::max(g.hi.x,x),std::max(g.hi.y,y),std::max(g.hi.z,z)};
                g.indices.push_back(i);
            }
            check(sum==255,"invalid skin weights");
        }
    }
    void test(const SCPortrait &p, const SCOutput &out) const {
        ++meshes;
        const Camera cam{p};
        const auto origin=sc_tile_origin(out.anchor,out.tile);
        const auto margin=[&](V3 q) {
            const auto at=cam.screen(q);
            const double x=(at.x-origin.x)/out.tile,y=(at.y-origin.y)/out.tile;
            return std::min({x,1-x,y,1-y});
        };
        const auto exact=[&](int i) {
            const auto &v=m.mesh.vertices[i];
            V3 q{};
            const V3 pos{v.position[0],v.position[1],v.position[2]};
            for (int j=0;j<4;++j) if (v.weights[j])
                q=q+transform(p,v.bones[j],pos)*(v.weights[j]/255.);
            return margin(q);
        };
        for (int b=0;b<p.boneCount;++b) {
            const auto &g=groups[b];
            if (g.indices.empty()) continue;
            double lower=1.;
            for (int k=0;k<8;++k)
                lower=std::min(lower,margin(transform(p,b,{k&1 ? g.lo.x : g.hi.x,
                    k&2 ? g.lo.y : g.hi.y,k&4 ? g.lo.z : g.hi.z})));
            if (lower<=edge+1.e-9)
                for (int i:g.indices) {
                    const double dist=exact(i);
                    if (dist<edge) {
                        edge=dist;
                        if (edge<.01) std::fprintf(stderr,"margin %.5f%%, yaw %.5f, vertex %d, bone %d\n",
                                                   100*edge,p.yaw,i,m.mesh.vertices[i].bones[0]);
                    }
                }
        }
#ifdef SC_VERIFY_DRAG_BOUNDS
        for (int i=0;i<m.mesh.vertexCount;++i)
            check(exact(i)+1.e-9>=edge,"skipped a vertex near the edge");
#endif
        check(edge>.01,"body near tile edge");
    }
};

struct Trial {
    const Bounds &bounds;
    const SCModel &m;
    std::unique_ptr<SCCompanion,decltype(&sc_destroy)> engine{sc_create(97),sc_destroy};
    SCCompanion *pet=engine.get();
    SCOptions opt=sc_defaults();
    SCInput in{};
    SCOutput out{};
    SCPortrait p{};
    int hz;
    Trial(const Bounds &test,int rate,double scale=1) : bounds(test),m(test.m),hz(rate) {
        opt.idleDelay=15;
        sc_use_model(pet,&m);
        sc_cursor_mode(pet,2);
        in.screen={-3840,-2160,3840,2160};
        in.pointer={-1920,-1080};
        in.scale=scale;
        wait(.5);
    }
    int style() const { return sc_drag_style(pet); }
    void tick(bool art=false) {
        const auto old=p;
        const auto prior=out;
        in.now+=1./hz;
        out=art ? sc_art_step(pet,opt,in) : sc_step(pet,opt,in);
        in.pressed=0;
        sc_portrait(pet,&p);
        ++frames;
        check(gap(in.pointer,out.hotspot)==0 && gap(out.anchor,p.anchor)==0,"cursor or anchor drift");
        check(out.grasp>=0 && out.grasp<=1 && p.boneCount==48 && p.span>0 && out.tile>0,"bad portrait");
        for (int i=0;i<p.boneCount;++i)
            for (float x:p.skin[i]) check(std::isfinite(x),"invalid skin matrix");
        bounds.test(p,out);
        if (!old.boneCount) return;
        // Bound local motion separately from root translation and heading.
        // Use the live swat allowance during a click and the ordinary gait
        // allowance the rest of the time, normalized to 120 Hz and size 108.
        const double turn=std::abs(std::remainder(p.yaw-old.yaw,6.283185307179586))*40;
        const double move=std::hypot(p.anchor.x-old.anchor.x,(p.anchor.y-old.anchor.y)/.374606593415912)/in.scale;
        if (out.clip==SCGrip || prior.clip==SCGrip) {
            const double shift=(gap(p.anchor,old.anchor)-gap(in.pointer,prior.hotspot))*hz/(120.*in.scale);
            maxShift=std::max(maxShift,shift);
            if (shift>14.) std::fprintf(stderr,"anchor step %.4f, old/new clips %d/%d\n",shift,prior.clip,out.clip);
            check(shift<=14.,"abrupt drag anchor");
        }
        const auto &r=m.rig;
        if (out.clip==SCGrip && style()==SCDragHangOn && out.grasp>.95) {
            for (int side:{0,1}) {
                for (int b:{r.arm[side],r.forearm[side]}) {
                    const auto &v=m.rig.rest[b].axes.y;
                    const double stretch=shadow::length(transform(p,b,v)-transform(p,b,{}));
                    minArm=std::min(minArm,stretch);
                    maxArm=std::max(maxArm,stretch);
                }
                const int b=r.hand[side];
                const double speed=shadow::length(joint(b)-transform(old,b,r.rest[b].at))*hz/120.;
                maxWrist=std::max(maxWrist,speed);
            }
            maxAnchor=std::max(maxAnchor,gap(p.anchor,old.anchor)*hz/(in.scale*120.));
        }
        for (int b:{r.pelvis,r.chest,r.head,r.hand[0],r.hand[1],r.foot[0],r.foot[1]}) {
            const auto delta=joint(b)-transform(old,b,r.rest[b].at);
            const double jump=(shadow::length(delta)*34.94-turn-1.1*move)*hz/120.;
            const double limit=out.clip==SCLeft || out.clip==SCRight || out.clip==SCBoth ? 26. : 14.;
            if (jump>=limit) std::fprintf(stderr,"joint %d, jump %.4f, clip %d, grasp %.5f\n",b,jump,out.clip,out.grasp);
            check(jump<limit,"joint discontinuity");
            if (out.clip==SCGrip) maxJump=std::max(maxJump,jump);
        }
    }
    void wait(double seconds) {
        for (int i=0;i<std::lround(seconds*hz);++i) tick();
    }
    void release() {
        in.hold=SCHoldNothing;
        in.held=0;
        wait(.75);
        check(style()==-1 && !out.holding && out.grasp==0 && out.clip==SCIdle,"release");
    }
    V3 joint(int b) const { return transform(p,b,m.rig.rest[b].at); }
    double handGap() const {
        const Camera cam{p};
        return std::min(gap(cam.screen(joint(m.rig.hand[0])),in.pointer),
                        gap(cam.screen(joint(m.rig.hand[1])),in.pointer))/p.span;
    }
};

// Interleave unrelated input before the first drag. No click, art stroke,
// other button, or object from our own window may consume the next gesture.
void filters(const Bounds &m) {
    Trial t(m,120,1.5);
    drag=-1;
    for (int duration:{4,9,14,90}) {
        t.in.held=t.in.pressed=SCPrimary;
        t.tick();
        for (step=1;step<=duration;++step) {
            t.in.pointer.x+=t.in.scale*(duration<10 ? 1.4 : 3.6/duration);
            t.tick();
            check(t.style()==-1 && !t.out.holding && t.out.clip!=SCGrip,"slipping click");
        }
        t.release();
    }
    for (unsigned buttons:std::array<unsigned,4>{SCSecondary,SCMiddle,SCSecondary|SCMiddle,8u}) {
        t.in.held=t.in.pressed=buttons;
        for (step=0;step<72;++step) {
            t.in.pointer.y+=1.;
            t.tick();
            check(t.style()==-1 && !t.out.holding,"non-primary button");
        }
        t.release();
    }
    t.in.held=t.in.pressed=SCPrimary;
    for (step=0;step<96;++step) {
        t.in.pointer.x-=2.;
        t.tick(true);
        check(t.style()==-1 && !t.out.holding && t.out.grasp==0,"drag in drawing mode");
    }
    t.release();
    for (int what:{SCHoldNote,SCHoldBall}) {
        t.in.held=t.in.pressed=SCPrimary;
        t.in.hold=what;
        for (step=0;step<90;++step) {
            t.in.pointer.y-=1.;
            t.tick();
            check(t.style()==-1 && t.out.holding==what,"explicit hold");
        }
        check(t.out.grasp>.9 && t.out.clip==(what==SCHoldNote ? SCGrip : SCCarry),"explicit clip");
        t.release();
    }
    t.in.hold=SCHoldDrag;
    t.wait(.5);
    check(t.style()==0,"unrelated input consumed a gesture");
    sc_drag_start_at(t.pet,SCDragCount-1);
    t.wait(.2);
    check(t.style()==0,"demo selector interrupted current drag");
    t.in.hold=SCHoldNote;
    t.tick();
    check(t.style()==-1 && t.out.holding==SCHoldNote,"explicit takeover");
    t.release();
    sc_reset(t.pet);
    t.wait(.5);
    t.in.hold=SCHoldDrag;
    t.wait(.4);
    check(t.style()==SCDragCount-1,"reset lost requested gesture");
    t.in.hold=SCHoldNothing;
    t.tick();
    t.in.hold=SCHoldDrag;
    t.tick();
    check(t.style()==0,"quick re-grab while paws still closing");
    t.release();

    // A second button or a switch from inferred to confirmed drag is not
    // another grab. Follow the same pointer while the arrow comes and goes.
    t.in.held=SCPrimary;
    for (step=0;step<120;++step) {
        t.in.pointer.x+=1.5;
        if (step==30) t.in.held|=SCSecondary;
        if (step==40) t.in.hold=SCHoldDrag;
        if (step==50) t.in.held=SCPrimary;
        if (step==60) sc_retarget(t.pet,0,t.opt.size);
        if (step==70) t.in.hold=SCHoldNothing;
        if (step==80) sc_retarget(t.pet,1,t.opt.size);
        t.tick();
        if (step>=16) check(t.style()==1%SCDragCount,"button mask or mode change restarted drag");
    }
    t.in.hold=SCHoldDrag;
    for (step=0;step<90;++step) {
        t.tick(true);
        check(t.style()==-1,"drawing retained confirmed drag");
    }
    check(!t.out.holding && t.out.grasp==0,"drawing grip did not fade");
    t.release();
}
// Repeat a real primary drag, a confirmed system drag without a pressed
// edge and a second primary drag in another heading for every roster entry.
void rotation(const Bounds &b,int hz,double scale) {
    Trial a(b,hz,scale);
    const std::array<SCPoint,4> directions{{{1,0},{0,1},{-1,0},{0,-1}}};
    for (int round=0;round<4;++round) {
        route=round%2 ? "recovered" : "ordinary";
        for (drag=0;drag<SCDragCount;++drag) {
            const SCPoint start=a.in.pointer;
            const auto dir=directions[(round+drag)%4];
            for (step=0;step<2*hz;++step) {
                const auto u=std::min(step/double(hz),1.13);
                const double d=scale*170*u,sway=scale*19*std::sin(5*u);
                a.in.pointer={start.x+d*dir.x-sway*dir.y,start.y+d*dir.y+sway*dir.x};
                a.in.hold=round%2 ? SCHoldDrag : SCHoldNothing;
                a.in.held=round%2 ? 0 : SCPrimary;
                a.in.pressed=(round==0 && step==0) ? SCPrimary : 0;
                a.tick();
                if (!step && !(round%2)) check(a.style()==-1 && a.out.clip==SCLeft,"click first");
                if (round%2 || u>=.12)
                    check(a.style()==drag && a.out.holding==SCHoldNote,"style order or lock");
                if (u>=.65) {
                    check(a.out.clip==SCGrip && a.out.grasp>.9,"lost grip");
                    contact=std::max(contact,a.handGap());
                }
            }
            closest=std::max(closest,a.handGap());
            settled=std::max(settled,gap(a.out.paws,a.in.pointer)/scale);
            check(closest<.65 && contact<.85,"held paw contact");
            a.release();
        }
        sc_reset(a.pet);
        a.wait(.4);
    }
}

// Compare an unstyled note with Two Paws. A selection must also leave the
// explicit ball's performance alone, regardless of where it sits in the deck.
using Signature=std::array<V3,32>;
Signature sample(const Bounds &b,int requested,int what) {
    route="signature";
    Trial a(b,60);
    const auto &r=b.m.rig;
    Signature result{};
    int n=0;
    drag=requested;
    if (requested>=0) sc_drag_start_at(a.pet,requested);
    a.in.hold=what;
    const bool ball=what==SCHoldBall;
    for (step=0;step<84;++step) {
        if (step<60) a.in.pointer.x+=2.;
        a.tick();
        check(a.style()==(what==SCHoldDrag ? requested : -1),"explicit object style");
        check(a.out.holding==(ball ? SCHoldBall : SCHoldNote),"object identity");
        if (step>=30) check(a.out.clip==(ball ? SCCarry : SCGrip) && a.out.grasp>.9,"object clip");
        if (step>=36 && step%12==0)
            for (int joint:{r.pelvis,r.chest,r.head,r.hand[0],r.hand[1],r.foot[0],r.foot[1],r.tail[0]})
                result[n++]=a.joint(joint);
    }
    return result;
}
double difference(const Signature &a,const Signature &b) {
    double d=0;
    for (size_t i=0;i<a.size();++i) d=std::max(d,shadow::length(a[i]-b[i]));
    return d;
}
void distinct(const Bounds &b) {
    std::array<Signature,SCDragCount> poses{};
    const auto note=sample(b,-1,SCHoldNote),ball=sample(b,-1,SCHoldBall);
    for (int i=0;i<SCDragCount;++i) {
        poses[i]=sample(b,i,SCHoldDrag);
        for (int j=0;j<i;++j) separation=std::min(separation,difference(poses[i],poses[j]));
        check(difference(note,sample(b,i,SCHoldNote))<1.e-5,"drag changed note pose");
        check(difference(ball,sample(b,i,SCHoldBall))<1.e-5,"drag changed ball pose");
    }
    check(separation>.01,"duplicate gestures");
    check(difference(poses[SCDragTwoPaws],note)<1.e-5,"original grip changed");
}

void picker(const Bounds &b,double width,double height,double baseline=.725) {
    route=baseline==.725 ? "picker" : "higher picker";
    Trial a(b,60);
    a.opt.size=std::clamp(std::min(width*.27,height*.47),50.,137.);
    a.in.pointer={-1920+.24*width,-1080+baseline*height};
    sc_reset(a.pet);
    sc_drag_start_at(a.pet,drag);
    constexpr double pi=3.141592653589793;
    for (step=0;step<=201;++step) {
        const double sec=step/60.,t=std::clamp((sec-.34)/2.35,0.,1.);
        const double ease=t*t*(3-2*t);
        a.in.pointer={-1920+width*(.5-.26*std::cos(2*pi*ease)),-1080+height*(baseline-.17*std::sin(pi*t))};
        a.in.held=sec>=.24 && sec<2.86 ? SCPrimary : 0;
        a.in.pressed=step==15 ? SCPrimary : 0;
        a.tick();
        if (sec>=.75 && sec<2.86) check(a.style()==drag,"picker lost selection");
        if (sec>=1.1 && sec<2.86) check(a.out.clip==SCGrip,"picker lost grip");
    }
    check(a.style()==-1 && !a.out.holding,"picker release");
}

// The gallery's 60 Hz cosine path, including the sharp change of heading.
void gallery(const Bounds &b) {
    route="gallery";
    Trial a(b,60);
    sc_reset(a.pet);
    a.opt.size=122;
    a.opt.idleDelay=35;
    a.in.screen={-500,-500,1000,1000};
    a.in.now=8.5-1./60;
    sc_drag_start_at(a.pet,drag);
    const struct Key { int at; double x,y; } keys[]={
        {-90,-56,-10},{18,-56,-10},{138,58,25},{177,-118,-18},{245,-65,17},{330,-65,17}};
    int i=0;
    for (step=-90;step<330;++step) {
        if (step>keys[i+1].at) ++i;
        const auto &from=keys[i],&to=keys[i+1];
        const double f=.5-.5*std::cos(3.141592653589793*(step-from.at)/(to.at-from.at));
        a.in.pointer={from.x+f*(to.x-from.x),from.y+f*(to.y-from.y)};
        a.in.held=step>=18 && step<277 ? SCPrimary : 0;
        a.in.pressed=step==18 ? SCPrimary : 0;
        a.tick();
        if (step>=50 && step<277) check(a.style()==drag,"gallery drag lost");
        if (step>=75 && step<277) {
            check(a.out.clip==SCGrip,"gallery clip");
            maxMoving=std::max(maxMoving,a.handGap());
        }
    }
    check(!a.out.holding && a.style()==-1,"gallery release");
}
void interrupt(const Bounds &b) {
    route="purr interruption";
    Trial a(b,120);
    sc_drag_start_at(a.pet,drag);
    sc_request(a.pet,SCPurr);
    a.wait(.8);
    a.in.hold=SCHoldDrag;
    for (step=0;step<120;++step) {
        a.in.pointer.x+=1.;
        a.tick();
        if (step>70) check(a.style()==drag && a.out.clip==SCGrip,"purr interruption");
    }
    route="note takeover";
    a.in.hold=SCHoldNote;
    a.tick();
    check(a.style()==-1 && a.out.holding==SCHoldNote,"note takeover");
    a.release();
}
}

int main(int argc,char **argv) {
    check(argc>1,"pass Assets/Cats/*.cat");
    for (int i=1;i<argc;++i) {
        name=argv[i];
        const auto model=SCModel::open(name);
        check(bool(model),"invalid model");
        const Bounds b(*model);
        if (i==1) filters(b);
        for (drag=0;drag<SCDragCount;++drag) {
            picker(b,320,186);
            picker(b,645,290);
            if (drag==SCDragHangOn) {
                picker(b,320,186,.55);
                picker(b,645,290,.55);
            }
            gallery(b);
            interrupt(b);
        }
        distinct(b);
        rotation(b,60,i%2 ? 1. : 1.5);
        if (i==1) rotation(b,120,2.);
    }
    check(minArm>.45 && maxArm<1.6,"Hang On arm distortion");
    check(settled<1.,"settled contact drift");
    std::printf("Largest anchor displacement beyond cursor travel %.4f pt/120 Hz\n",maxShift);
    std::printf("Hang On arm scale %.4f..%.4f, max wrist displacement %.4f units, max root %.4f pt/120 Hz\n",
                minArm,maxArm,maxWrist,maxAnchor);
    std::printf("%d pets, %d styles, %d frames, %d mesh projections, %llu checks; minimum margin %.3f%%, "
                "hand gap %.4f moving / %.4f settled / %.4f gallery, reported contact error %.4f pt, "
                "minimum pose separation %.4f model units, largest corrected grip step %.4f pt/120 Hz\n",
                argc-1,int(SCDragCount),frames,meshes,static_cast<unsigned long long>(checks),
                100*edge,contact,closest,maxMoving,settled,separation,maxJump);
}
