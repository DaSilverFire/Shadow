// Verify the performance at the actual host boundary. Each attempted
// interaction is driven through the route and the live solved skeleton.
#include "Model.hpp"
#include "Acting.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <memory>
#include <set>

namespace {
using Trip = std::unique_ptr<SCRoam, decltype(&sc_roam_destroy)>;
using Actor = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>;
constexpr SCDisplay room{-1760.,90.,1520.,920.};
constexpr SCRoamOptions options{1,1,1,1,0,0,{}};
constexpr double size = 108;
constexpr SCPoint attention{350.,580.};

double gap(SCPoint a, SCPoint b) { return std::hypot(a.x-b.x,a.y-b.y); }
SCPoint offset(const SCPortrait &p, int i) {
    const auto &v=p.pools[i];
    const double c=std::cos(p.yaw), s=std::sin(p.yaw);
    const double high=(v[0]*s+v[1]*c)*std::sin(p.elevation)+v[2]*std::cos(p.elevation);
    return {(v[0]*c-v[1]*s)*p.span,-high*p.span};
}
void check(const SCRoamFrame &f) {
    assert(f.age>=0 && f.phase>=0 && f.phase<=1 && f.air>=0);
    assert(std::isfinite(f.yaw+f.play+f.beat+f.pace+f.anchor.x+f.anchor.y));
    assert(std::abs(f.ground.y-f.air-f.anchor.y)<.0001 && f.ground.x==f.anchor.x);
    assert(f.anchor.x>=room.left && f.anchor.x<room.left+room.width);
    assert(f.anchor.y>=room.top && f.anchor.y<room.top+room.height);
    if (sc_roam_resting(f)) {
        assert(!f.meme && !f.item && !f.air && f.elapsed>=.72);
        assert(f.clip==SCIdle || f.clip==SCSleep || f.clip==SCSit);
    }
}
void crossing(int hz) {
    Trip r(sc_roam_create(15910),sc_roam_destroy);
    sc_roam_start(r.get(),room,size,{-1460.,717.},-.81);
    SCRoamSurface window{49,{-1020.,417.,608.,468.},1};
    sc_roam_observe(r.get(),&window,1,0.);
    sc_roam_try(r.get(),SCRoamJump);
    auto tick = [&] { auto f=sc_roam_advance(r.get(),1./hz,1.,attention,options); check(f); return f; };
    auto f=tick();
    bool waited=false, lifted=false, landed=false, settled=false;
    double peak=0;
    for(int n=1;n<4*hz;++n) {
        auto next=tick();
        assert(gap(next.anchor,f.anchor)<16*size/hz);
        assert(std::abs(shadow::wrap(next.yaw-f.yaw))<7.6/hz);
        f=next;
        if(f.move==SCRoamPerch) { settled=f.clip==SCLower; break; }
        assert(f.move==SCRoamJump && f.clip==SCPounce && !sc_roam_resting(f));
        if(f.phase<.22) { assert(!lifted && f.air<.001); waited=true; }
        if(f.air>.01) { assert(waited && !landed && f.phase>=.22 && f.phase<=.68); lifted=true; }
        if(f.contact>.01) { assert(f.phase>=.68 && f.air<.001 && lifted); landed=true; }
        peak=std::max(peak,f.air);
    }
    assert(waited && lifted && landed && settled && peak>.30*size);
    const auto before=f.anchor;
    window.box.top+=28;
    window.box.left-=19;
    sc_roam_observe(r.get(),&window,1,4.);
    for(int i=0;i<hz/2;++i) {
        auto next=tick();
        assert(gap(f.anchor,next.anchor)<300./hz);
        f=next;
    }
    assert(std::abs(f.anchor.y-before.y-28)<1 && f.ledge==49);
    assert(std::abs(f.anchor.x-before.x+19)<1);
    sc_roam_observe(r.get(),nullptr,0,4.55);
    auto free=tick();
    assert(!free.ledge && free.move==SCRoamJump && gap(f.anchor,free.anchor)<1.);
    sc_roam_start(r.get(),room,size,{-1590.,717.},2.1);
    int walk=0, trot=0, sprint=0, rest=0;
    SCRoamOptions plain{};
    for (int n=0;n<85*hz;++n) {
        const auto next=sc_roam_advance(r.get(),1./hz,1.,attention,plain);
        check(next);
        if(n) {
            assert(std::abs(shadow::wrap(next.yaw-f.yaw))<=6.51/hz);
            if (next.move==SCRoamWalk && next.clip==f.clip && next.clip!=SCIdle) {
                const double forward=std::remainder(next.phase-f.phase,1.);
                assert(forward>=-.00001 && forward<=4.601/hz);
            }
        }
        walk+=next.clip==SCWalk; trot+=next.clip==SCTrot; sprint+=next.clip==SCRun;
        rest+=sc_roam_resting(next);
        f=next;
    }
    assert(walk>hz && trot>hz && sprint>hz && rest>hz);
}

void footing(const SCModel &m) {
    Trip r(sc_roam_create(7813),sc_roam_destroy);
    Actor a(sc_create(7820),sc_destroy);
    sc_use_model(a.get(),&m);
    sc_roam_start(r.get(),room,size,{-1510.,745.},.11);
    SCRoamFrame before{};
    SCPortrait last{};
    int contacts=0, supported=0, frozen=0;
    for(int i=0;i<60*11;++i) {
        const auto f=sc_roam_advance(r.get(),1./60,1.,attention,{});
        SCPortrait p{};
        sc_roam_pose(a.get(),f,sc_defaults(),f.age,&p);
        if (f.move==SCRoamWalk && f.move==before.move &&
            (f.clip==SCWalk || f.clip==SCRun || f.clip==SCTrot)) {
            const auto a0=shadow::floorOf(before.anchor), a1=shadow::floorOf(f.anchor);
            const double run=shadow::length(a1-a0);
            if (run>.6*size/60) {
                const shadow::Facing start(last.yaw,last.span), stop(p.yaw,p.span);
                for(int n=3;n<7;++n) {
                    const auto &v=p.pools[n], &w=last.pools[n];
                    if(v[2]>.193 || w[2]>.193) continue;
                    const auto was=a0+start.floor({w[0],w[1],0});
                    const auto now=a1+stop.floor({v[0],v[1],0});
                    ++contacts;
                    if(shadow::length(now-was)<.10*run) ++supported;
                }
            }
            if (i%19==0) {
                const auto hold=sc_roam_advance(r.get(),0.,1.,attention,{});
                SCPortrait duplicate{};
                sc_roam_pose(a.get(),hold,sc_defaults(),f.age,&duplicate);
                assert(f.phase==hold.phase && hold.clip==f.clip && !gap(f.anchor,hold.anchor));
                assert(!gap(p.head,duplicate.head));
                for(int n=3;n<7;++n) assert(!gap(offset(p,n),offset(duplicate,n)));
                ++frozen;
            }
        }
        before=f; last=p;
    }
    assert(contacts>60 && supported>.94*contacts && frozen>1);
}

constexpr double taps[9][3]={{},{.66,2.65},{},{.86,2.39,4.14},{3.34},{.78,3.23},{1.56,3.68},{},{}};
double nearest[9]{}, minFace[9]{1,1,1,1,1,1,1,1,1}, head[9]{}, propTravel[9]{};
int contacts[9]{}, frames=0;
void perform(const SCModel &m, int item, int side, int hz) {
    Trip r(sc_roam_create(311),sc_roam_destroy);
    Actor actor(sc_create(311),sc_destroy);
    sc_use_model(actor.get(),&m);
    const SCPoint start{side>0 ? -1480. : -481.,716.};
    sc_roam_start(r.get(),room,size,start,-2.12*side);
    SCRoamOptions opt = options;
    opt.nextToy=item;
    SCRoamFrame before{};
    SCPortrait last{};
    SCPoint prev{};
    int pops[3]{}, hits=0;
    bool play=false, flight=false, tucked=false;
    for (int i=-hz/3; i<6*hz; ++i) {
        if (i==0) sc_roam_try(r.get(),item==SCRoamBall ? SCRoamToss:SCRoamChase);
        const auto f=sc_roam_advance(r.get(),1./hz,1.,attention,opt);
        check(f);
        SCPortrait p{};
        auto out=sc_roam_pose(actor.get(),f,sc_defaults(),f.age,&p);
        assert(out.anchor.x==p.anchor.x && out.anchor.y==p.anchor.y && p.poolCount>=6 && p.boneCount==48);
        if (i<0) { before=f; last=p; continue; }
        if (!f.item) break;
        ++frames;
        assert(f.item==item && !sc_roam_resting(f));
        assert(gap(before.anchor,f.anchor)<10*size/hz && std::abs(shadow::wrap(f.yaw-before.yaw))<6.8/hz);
        head[item]=std::max(head[item],gap(last.head,p.head)*hz/size);
        play |= f.play>.93;
        flight |= f.air>.08*size;
        tucked |= f.clip==SCPeek;
        const auto main=sc_roam_prop(f,&p,0);
        assert(main.scale>0 && std::isfinite(main.offset.x+main.offset.y+main.twist));
        const SCPoint now{f.anchor.x+main.offset.x,f.anchor.y+main.offset.y};
        if(i>0) propTravel[item]=std::max(propTravel[item],gap(prev,now)*hz/size);
        prev=now;
        if(item==SCRoamBubbles) {
            for(int k=0;k<3;++k) {
                const auto bubble=sc_roam_prop(f,&p,k);
                assert(bubble.scale>0 && bubble.opacity>=0 && bubble.opacity<=1);
                if(bubble.spark>.1) ++pops[k];
                if(f.elapsed>taps[item][k]+.09) assert(!bubble.opacity);
            }
        }
        for(int k=0;k<3;++k) {
            const auto moment=taps[item][k];
            if(moment>0 && before.elapsed<moment && f.elapsed>=moment) {
                const auto target=sc_roam_prop(f,&p,item==SCRoamBubbles?k:0);
                auto at=target.offset;
                minFace[item]=std::min(minFace[item],gap(at,p.head)/size);
                if(item==SCRoamFeather) {
                    const double c=std::cos(target.twist), s=std::sin(target.twist);
                    at.x+=(-4.*side*c-19.*s)*.82;
                    at.y+=(19.*c-4.*side*s)*.82;
                }
                const double d=std::min(gap(at,offset(p,3)),gap(at,offset(p,5)))/size;
                nearest[item]=std::max(nearest[item],d);
                ++hits; ++contacts[item];
            }
        }
        before=f; last=p;
    }
    int expected=0;
    for(auto hit:taps[item]) expected+=hit>0;
    assert(play && hits==expected);
    assert(flight==(item==SCRoamMouse || item==SCRoamBall || item==SCRoamBox || item==SCRoamButterfly));
    assert(tucked==(item==SCRoamBox));
    if(item==SCRoamBubbles) for (auto count:pops) assert(count>0);
}
}
int main(int argc, char **argv) {
    assert(argc>1);
    for(int hz:{30,60,120,165}) crossing(hz);
    for(int i=1;i<argc;++i) {
        auto m=SCModel::open(argv[i]); assert(m);
        footing(*m);
        for(int item=1;item<=8;++item) {
            perform(*m,item,-1,30);
            perform(*m,item,1,60);
        }
    }
    constexpr double distanceLimit[9]={0,.145,0,.115,.12,.06,.065,0,0};
    for (int i=1;i<=8;++i) {
        assert(head[i]<5.5 && propTravel[i]<10.);
        assert(nearest[i]<distanceLimit[i] || !contacts[i]);
        if (i==SCRoamBubbles) assert(minFace[i]>.25);
        if (i==SCRoamFeather) assert(minFace[i]>.34);
        if (i==SCRoamFood || i==SCRoamBox) assert(propTravel[i]<.00001);
    }
    std::printf("Free Roam route checks and %d live poses for %d pets passed\n",frames,argc-1);
}
