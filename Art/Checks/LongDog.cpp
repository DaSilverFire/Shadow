// Exercise the native wait adapter contract, the two elastic ends of the
// performance, and the paw and pointer paths while it is interrupted.
#include "LongDog.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
using namespace shadow;

namespace {
void animation(const SCModel &model,int hz,double speed) {
    LongDogSpin spin;
    double turn = 0, last = 0, widest = 0;
    const double dt = 1./hz;
    for (int i=0; i<5*hz; ++i) {
        const bool waiting = i<4*hz;
        spin.step(dt,speed,waiting,false);
        auto p = model.standing;
        spin.pose(p,model);
        Bones b{};
        solve(model.rig,p,b);
        spin.fitBack(model.rig,b);
        const auto rear = b[model.rig.pelvis], front = b[model.rig.chest];
        const double spine = length(front.at-rear.at);
        assert(spine > .73 && spine < 2.21);
        widest = std::max(widest,spine);
        const double a = spin.view(0.);
        const double delta = std::remainder(a-last,2*pi);
        if (waiting) turn += delta;
        assert(std::abs(delta)<20*dt);
        if (spin.rise==1.) {
            assert(rear.stretch.y <= 1.01 && front.stretch.y <= 1.01);
            assert(length(b[model.rig.tail[0]].at-rear.at)<.48);
        }
        last = a;
    }
    assert(widest>1.99 && turn>2*tau && !spin.active() && spin.angle==0 && spin.scale()==1);
    for (int stop=1;stop<=2*hz;stop+=std::max(1,hz/12)) {
        spin = {};
        for (int i=0;i<stop;++i) spin.step(dt,speed,true,false);
        spin.step(dt,speed,false,true);
        spin.step(dt,speed,true,false);
        for (int i=0;i<hz;++i) spin.step(dt,speed,false,false);
        assert(!spin.active() && spin.view(.41)==.41);
    }
}
// The ring and the paw should land together, even if the user released
// the button before the stretched pose had time to unwind.
void interruptWait(const SCModel &model,int hz,double speed) {
    constexpr int inputs[] = {SCPrimary, SCSecondary, SCMiddle, 0};
    for (int button : inputs) {
        for (double stop : {.05,.14,.27,.42,.51,.67,.79,.98,1.12,1.27,1.34,1.55,1.70,1.91,2.23,2.53}) {
            auto c = std::unique_ptr<SCCompanion,decltype(&sc_destroy)>(sc_create(809),sc_destroy);
            sc_use_model(c.get(),&model);
            sc_cursor_mode(c.get(),2);
            SCInput in{};
            in.pointer = {-650.5,57.75};
            in.screen = {-1600,-220,1600,940};
            in.scale = 1;
            SCOptions options = sc_defaults();
            options.speed = speed;
            const int press = int(stop*hz);
            int hits = 0;
            bool roll = false;
            for (int n=-hz;n<press+int(1.2*hz);++n) {
                in.now = 5+double(n)/hz;
                if (!n) sc_loading(c.get(),SCWaitLongDog);
                if (n == press) sc_loading(c.get(),SCWaitOff);
                in.pressed = n==press ? button : 0;
                in.held = n>=press && n<press+std::max(1,hz/25) ? button : 0;
                in.scroll = n==press && !button ? 18 : 0;
                const auto frame = sc_step(c.get(),options,in);
                assert(frame.hotspot.x==in.pointer.x && frame.hotspot.y==in.pointer.y);
                const auto &ring = frame.rings[0];
                if (ring.age == 0) {
                    ++hits;
                    const int clip = button==SCPrimary ? SCLeft : button==SCSecondary ? SCRight : SCBoth;
                    assert(frame.clip==clip && n>=press);
                    assert((n-press)*speed/hz <= .4*sc_clip(clip).seconds + .001);
                    assert(ring.at.x==in.pointer.x && ring.at.y==in.pointer.y);
                    SCPortrait p{};
                    sc_portrait(c.get(),&p);
                    assert(std::abs(p.elevation-elevation)<1.e-6);
                    assert(std::abs(p.span-spanFor(options.size))<1.e-5);
                }
                if (!button && frame.clip==SCRoll && (n-press)*speed/hz >= .18 && !roll) {
                    SCPortrait p{};
                    sc_portrait(c.get(),&p);
                    assert(std::abs(p.elevation-elevation)<1.e-6);
                    roll = true;
                }
            }
            assert(button ? hits==1 : roll && !hits);
        }
    }
}
void desktop(const SCModel &model,int hz) {
    auto engine = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>(sc_create(800),sc_destroy);
    sc_use_model(engine.get(),&model);
    sc_cursor_mode(engine.get(),2);
    SCInput input{};
    input.screen={-2000,-150,1600,970};
    input.scale=1;
    input.pointer={-1577.125,212.75};
    SCOptions o=sc_defaults();
    bool seen=false;
    for (int t=0;t<5*hz;++t) {
        input.now+=1./hz;
        const bool loading=t>=hz && t<4*hz;
        if (t==hz) sc_loading(engine.get(),sc_wait_style(&model,SCWaitChase,0));
        if (t==4*hz) sc_loading(engine.get(),SCWaitOff);
        input.pressed=t==4*hz ? SCPrimary:0;
        const auto f=sc_step(engine.get(),o,input);
        SCPortrait p{};
        sc_portrait(engine.get(),&p);
        assert(p.boneCount==48 && input.pointer.x==f.hotspot.x && input.pointer.y==f.hotspot.y);
        assert(p.anchor.x==f.anchor.x && p.anchor.y==f.anchor.y);
        if (loading && t>2*hz) {
            seen |= p.elevation>.85;
            assert(p.markCount==0 && f.clip==SCLoading);
        }
        for (int j=0;j<p.boneCount;++j)
            for (float v:p.skin[j]) assert(std::isfinite(v));
        if (t>4.9*hz) assert(std::abs(p.elevation-elevation)<1e-6 && f.clip!=SCLoading);
    }
    assert(seen);
}
}

int main(int argc,char **argv) {
    assert(argc>1);
    assert(sc_wait_style(nullptr,SCWaitChase,0)==SCWaitChase);
    for (int i=1;i<argc;++i) {
        auto model=SCModel::open(argv[i]);
        assert(model);
        const bool special=!std::strcmp(model->name,"Frankie") || !std::strcmp(model->name,"Pretzel")
                           || !std::strcmp(model->name,"Schnitzel");
        for (int kind : {SCWaitSpinner,SCWaitChase}) {
            assert(sc_wait_style(model.get(),kind,0)==(special ? SCWaitLongDog : kind));
            assert(sc_wait_style(model.get(),kind,1)==SCWaitSpinner);
        }
        assert(sc_wait_style(model.get(),SCWaitOff,0)==SCWaitOff);
        if (!special) continue;
        for (int hz : {24,30,60,120,144}) {
            for (double speed : {.5,.8,1.,1.35,2.}) {
                animation(*model,hz,speed);
                interruptWait(*model,hz,speed);
            }
            desktop(*model,hz);
        }
        std::printf("%s · 1,200 clicks and 400 scrolls at five speeds and five refresh rates, full recovery\n",model->name);
    }
}
