#include "Model.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

// An editor-only performance. The three weight-bearing feet stay put.
using namespace shadow;
namespace {
V3 pivot(const SCModel &pet, const SCPortrait &pose, int bone) {
    const auto point = pet.rig.rest[bone].at;
    const auto *m = pose.skin[bone];
    auto axis = [&](int i) { return m[i]*point.x + m[i+1]*point.y + m[i+2]*point.z + m[i+3]; };
    return {axis(0),axis(4),axis(8)};
}
}

int main(int argc, char **argv) {
    assert(argc > 1);
    int frames = 0;
    for (int n=1;n<argc;++n) {
        auto m = SCModel::open(argv[n]);
        assert(m);
        const auto &r = m->rig;
        SCPortrait base{}, prev{};
        sc_model_beans(m.get(),0,0,240,&base);
        prev = base;
        for (int i=0;i<=90;++i) {
            SCPortrait p{};
            sc_model_beans(m.get(),i/90.,0,240,&p);
            assert(p.boneCount == 48 && p.span == base.span && p.markCount==0);
            for (int j=0;j<p.boneCount;++j)
                for (float x:p.skin[j]) assert(std::isfinite(x));
            const int raised=r.hand[0];
            for (int bone:{r.hand[1],r.foot[0],r.foot[1]})
                assert(length(pivot(*m,p,bone)-pivot(*m,base,bone)) < .0005);
            assert(length(pivot(*m,p,raised)-pivot(*m,prev,raised)) < .055);
            if (i==90) {
                assert(pivot(*m,p,raised).z > pivot(*m,base,raised).z+.38);
                assert(p.skin[raised][6] > .82);
            }
            auto original=p;
            sc_shape_head(m.get(),0,0,&p);
            assert(!std::memcmp(&original,&p,sizeof p));
            for (int amount:{-100,100}) {
                auto scaled=p;
                sc_shape_head(m.get(),amount,amount,&scaled);
                assert(length(pivot(*m,p,r.head)-pivot(*m,scaled,r.head)) < 1e-5);
                for (int j=17;j<48;++j) assert(!std::memcmp(p.skin[j],scaled.skin[j],sizeof p.skin[j]));
                const auto from = pivot(*m,p,r.head);
                const auto to = pivot(*m,scaled,r.head);
                for (int bone : {r.ear[0],r.ear[1],r.eye[0],r.eye[1],r.jaw})
                    assert(length((pivot(*m,p,bone)-from)*(1+amount*.001)-(pivot(*m,scaled,bone)-to)) < 1e-5);
            }
            prev=p;
            ++frames;
        }
        SCPortrait invalid{};
        sc_model_beans(m.get(),std::numeric_limits<double>::infinity(),0,200,&invalid);
        assert(!invalid.boneCount);
    }
    std::printf("%d models, %d paw poses, three feet planted and pads facing forward. Head and ear pivots verified.\n",
                argc-1,frames);
}
