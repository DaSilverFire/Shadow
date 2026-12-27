// Every costume mounted on every valid head including creator sculpts.
// Measure the actual skinned vertices. A radial bound covers all headings.
#include "Model.hpp"
#include "Follow.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace shadow;

namespace {
V3 place(const float *m, const float *p) {
    auto row = [&](int i) {return m[i]*p[0] + m[i+1]*p[1] + m[i+2]*p[2] + m[i+3];};
    return {row(0),row(4),row(8)};
}

void check(const SCModel &model, const SCVertex *skin, int kind, const char *label) {
    SCMemeMesh kit{};
    const auto &mesh = model.mesh;
    auto *owner = sc_meme_make(&model,kind,skin,mesh.vertexCount,&kit);
    if (sc_meme_species(kind) != int(model.species)) {
        assert(!owner && !kit.vertices && !kit.indexCount);
        return;
    }
    assert(owner && kit.vertexCount > 0 && kit.indexCount > 0 && kit.indexCount%3 == 0);
    assert(kit.fit.kind == kind && kit.vertexCount < 20000);
    for (int i=0; i<kit.indexCount; ++i)
        assert(kit.indices[i] < unsigned(kit.vertexCount));
    for (int i=0; i<kit.vertexCount; ++i) {
        const auto &v = kit.vertices[i];
        assert(v.bones[0] < 48 && v.weights[0]==255);
        const auto *n = v.normal;
        assert(std::abs(length({n[0],n[1],n[2]})-1)<.0001);
        assert(v.uv[0]>=0 && v.uv[0]<=65535 && v.uv[1]>=0 && v.uv[1]<=255);
    }
    double radius = 0, high = 0, low = 0, reach = 0;
    int when = 0;
    for (int i=0; i<=120; ++i) {
        SCPortrait p{};
        sc_model_flourish(&model,kind,i/120.,-1,.04+i/300.,0,108,&p);
        assert(p.boneCount == 48);
        if (i && i<120) assert(p.reaction == kind && std::abs(p.reactionPhase-i/120.) < 1.e-6);
        const auto plain = p;
        const auto extra = sc_meme_pose(kit.fit,&p);
        assert(extra>=0 && extra<.52 && p.boneCount==48);
        reach = std::max(reach,double(extra));
        assert(!std::memcmp(p.skin, plain.skin, 43*12*sizeof(float)));
        for (int j=0; j<kit.vertexCount; ++j) {
            const auto &v = kit.vertices[j];
            V3 q = place(p.skin[v.bones[0]], v.position);
            assert(std::isfinite(q.x+q.y+q.z));
            const double r = std::hypot(q.x,q.y);
            if (r>radius) {radius=r;when=i;}
            high = std::max(high,q.z*upright + r*depth);
            low = std::min(low,q.z*upright - r*depth);
        }
    }
    assert((kind == SCFlourishSnoop) == (reach > 0));
    std::printf("%s %d %d %d %.4f %.4f %.4f %d\n",label,kind,kit.vertexCount,kit.indexCount,radius,high,low,when);
    std::fflush(stdout);
    assert(radius < 2.38 && high < 4.76 * sc_pivot_y() && low > -4.76 * (1-sc_pivot_y()));
    sc_meme_free(owner);
}
}

int main(int argc,char **argv) {
    assert(argc>1);
    for (int i=1;i<argc;++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        const auto &mesh = m->mesh;
        for (int k=0;k<=sc_look_count();++k) {
            const auto look = sc_look_info(k);
            if (k && std::strcmp(look.base,m->name)) continue;
            std::vector<SCVertex> fitted(mesh.vertexCount);
            if (k) assert(sc_model_look(m.get(),k,-1,fitted.data(),mesh.vertexCount));
            for (int id = SCFlourishGnarp; id<=SCFlourishSleuth; ++id)
                check(*m,k?fitted.data():mesh.vertices,id,k?look.key:m->name);
        }
    }
}
