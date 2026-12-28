// Exercise the same C entry points used by both native spare-screen hosts.
#include "Model.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>

namespace {
using Trip = std::unique_ptr<SCRoam, decltype(&sc_roam_destroy)>;
using Actor = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>;
constexpr SCPoint center{-657.,485.};
constexpr SCDisplay work{-1350.,-60.,1350.,896.};
constexpr double height = 108;
constexpr SCRoamOptions lively{1,1,1,1,SCRoamFeather,0,{}};
void checkMarks(const SCPortrait &p) {
    assert(p.boneCount==48 && p.markCount >= 0 && p.markCount <= SCMarkLimit);
    for (int i = 0; i < p.markCount; ++i) {
        const auto &mark = p.marks[i];
        assert(mark.kind >= 0 && mark.kind < SCMarkKindCount);
        assert(std::isfinite(mark.at.x+mark.at.y+mark.angle+mark.size+mark.squash));
        assert(mark.alpha > 0 && mark.alpha <= 1 && mark.size > 0 && mark.size < height*.49);
        assert(std::hypot(mark.at.x,mark.at.y) < 1.7*height);
    }
}
void requests(const SCModel &model) {
    const int family = int(model.species);
    Actor actor(sc_create(183),sc_destroy);
    sc_use_model(actor.get(),&model);
    Trip trip(sc_roam_create(782),sc_roam_destroy);
    auto *route = trip.get();
    double time=0;
    const auto draw = [&](const SCRoamFrame &frame) {
        SCPortrait pose{};
        auto out=sc_roam_pose(actor.get(),frame,sc_defaults(),time,&pose);
        assert(out.anchor.x==pose.anchor.x && out.anchor.y==pose.anchor.y);
        double phase=-1;
        const int cue=sc_motion_progress(actor.get(),&phase);
        const int paired[]={17,19,25,26,27,28,29,31,33,35,37,40,41,43,45,46,47,48,49,50,51,52,53,54,55,56};
        static_assert(std::size(paired)==SCFlourishCount-SCFlourishCheer);
        int sound=0;
        for (int j=0; j<int(std::size(paired)); ++j)
            if (frame.meme==paired[j]) sound=SCFlourishCheer+j;
        assert(cue == sound && phase == (sound ? frame.memePhase : 0.));
        assert(!sc_flourish_active(actor.get()));
        checkMarks(pose);
        return pose;
    };
    auto step=[&](SCRoamOptions options=lively) {
        time+=1./60;
        return sc_roam_advance(route,1./60,1.,center,options);
    };
    for (int k=1;k<=sc_roam_meme_count();++k) {
        sc_roam_start(route,work,height,center,3.033);
        assert(!sc_roam_try_meme(route,k));
        sc_roam_memes(route,family);
        const bool accepts = sc_roam_meme_species(k)==family;
        assert(bool(sc_roam_try_meme(route,k))==accepts);
        if (!accepts) {
            SCPortrait rejected{};
            sc_model_roam_meme(&model,k,.46,1,.1,.3,height,&rejected);
            assert(!rejected.boneCount && !step().meme);
            continue;
        }
        const double seconds=sc_roam_meme_seconds(k);
        assert(seconds>=1.5 && seconds<=3.5);
        double previous=0, yaw=3.033;
        int frames=0, marks=0, middle=0;
        for (;;) {
            auto frame=step();
            if (!frame.meme) break;
            const auto pose=draw(frame);
            assert(frame.move==SCRoamWatch && frame.clip==SCIdle && frame.meme==k && !frame.item);
            assert(frame.anchor.x==center.x && frame.anchor.y==center.y && !frame.ledge);
            assert(frame.memePhase>=previous && frame.memePhase<=1 && std::abs(frame.memeSide)==1);
            assert(std::abs(std::remainder(frame.yaw-yaw,6.283185307179586))<.141);
            assert(frame.memePhase-previous<.010);
            if (frame.memePhase>0 && frame.memePhase<1) ++middle;
            previous=frame.memePhase;
            yaw=frame.yaw;
            marks+=pose.markCount;
            assert(++frames<260);
        }
        assert(previous==1 && std::abs(middle/60.-seconds)<.021 && marks>0);
        // The route must yield to a visitor and quiet mode, even mid-beat.
        for (int mode=0;mode<4;++mode) {
            assert(sc_roam_try_meme(route,k));
            for (int j=0;j<61;++j) assert(step().meme==k);
            auto opt=lively;
            if (mode==0) { opt.visiting=1; opt.visitor=center; }
            if (mode==1) opt.tricks=0;
            if (mode==2) sc_roam_memes(route,-1);
            if (mode==3) sc_roam_try(route,SCRoamChase);
            auto interrupted=step(opt);
            assert(!interrupted.meme && !interrupted.memePhase && !interrupted.memeSide);
            if (mode<3) assert(draw(interrupted).markCount==0);
            else assert(interrupted.item==SCRoamFeather);
            sc_roam_start(route,work,height,center,-.4);
            sc_roam_memes(route,family);
        }
        sc_roam_stop(route);
        assert(!sc_roam_try_meme(route,k) && step().size==0);
    }
}
void rotation(int family,int hz) {
    Trip trip(sc_roam_create(41191),sc_roam_destroy);
    auto *route=trip.get();
    sc_roam_start(route,work,height,center,.2);
    sc_roam_memes(route,family);
    auto tick=[&](SCRoamOptions o = lively) { return sc_roam_advance(route,1./hz,1.,center,o); };
    std::set<int> all,seen;
    for(int k=1;k<=sc_roam_meme_count();++k) if(sc_roam_meme_species(k)==family) all.insert(k);
    for(size_t i=0;i<all.size();++i) {
        assert(sc_roam_try_meme(route,0));
        const auto f=tick();
        assert(all.count(f.meme) && seen.insert(f.meme).second);
    }
    assert(seen==all);
    sc_roam_start(route,work,height,center,.1);
    sc_roam_memes(route,family);
    seen.clear();
    int cycles=0, prior=0, last=0, toys=0;
    bool sleeping=false, hidden=false;
    for (int n=0;n<600*hz;++n) {
        auto f=tick();
        if (f.meme && f.meme!=prior) {
            assert(all.count(f.meme) && seen.insert(f.meme).second);
            assert(last!=f.meme && !f.item && !f.ledge && f.sink==0);
            last=f.meme;
            if(seen==all) { ++cycles; seen.clear(); }
        }
        prior=f.meme;
        toys+=f.item!=0;
        sleeping |= f.clip==SCSleep;
        hidden |= f.move==SCRoamUnder;
    }
    assert(cycles>=3 && toys>0 && sleeping && hidden);
    auto still = lively;
    still.tricks=0;
    for(int n=0;n<90*hz;++n) assert(!tick(still).meme);
    sc_roam_memes(route,-1);
    for(int n=0;n<90*hz;++n) assert(!tick().meme);
    sc_roam_start(route,work,height,center,.2);
    sc_roam_memes(route,family);
    sc_roam_try(route,SCRoamJump);
    assert(tick().move==SCRoamJump && sc_roam_try_meme(route,0));
    for(int n=0;n<3*hz;++n) {
        const auto f=tick();
        if(f.move==SCRoamJump) assert(!f.meme);
        if(f.meme) { assert(f.air==0 && !f.ledge); return; }
    }
    assert(false && "A pending performance was lost during the jump");
}
} // namespace
int main(int argc, char **argv) {
    assert(argc>1 && sc_roam_meme_count()==56 && sc_roam_meme_species(-1)==-1);
    assert(!sc_roam_meme_seconds(sc_roam_meme_count()+1) && !*sc_roam_meme_name(0));
    for(int family=0;family<SCSpeciesCount;++family)
        for(int hz : {12,30,60,120}) rotation(family,hz);
    for(int n=1;n<argc;++n) {
        auto model=SCModel::open(argv[n]);
        assert(model);
        requests(*model);
    }
    std::printf("Free Roam rotation, preview, marks and interruptions passed for %d pets at four refresh rates\n",argc-1);
}
