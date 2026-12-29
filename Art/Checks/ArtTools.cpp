// Run with the shared engine and the .cat files. Exercise both tools
// across the stock bodies and creator sculpts without any GUI or input.
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

namespace {
using namespace shadow;
int tools = 0, poses = 0;
double radius = 0, high = 0, low = 0, eyeGap = 10;

V3 read(const float *p) { return {p[0],p[1],p[2]}; }

void check(const SCModel &pet, const SCVertex *points, int tool) {
    SCMemeMesh mesh{};
    std::unique_ptr<SCArtKit, decltype(&sc_art_free)> kit(
        sc_art_make(&pet,tool,points,pet.mesh.vertexCount,&mesh), sc_art_free);
    assert(kit && mesh.fit.kind == tool && mesh.vertices && mesh.indices);
    assert(mesh.fit.tipY < -1.06 && mesh.fit.tipY > -1.96);
    assert(mesh.vertexCount > 100 && mesh.vertexCount < 1024 && mesh.indexCount == 6*(mesh.vertexCount-2));
    std::set<int> dyes;
    const auto vertex = [&](uint32_t i) -> const SCVertex & {
        assert(i < uint32_t(mesh.vertexCount));
        return mesh.vertices[i];
    };
    for (int i=0; i<mesh.vertexCount; ++i) {
        const auto &v = vertex(i);
        assert(v.bones[0] == 5 && v.weights[0] == 255);
        assert(!v.weights[1] && !v.weights[2] && !v.weights[3]);
        assert(std::abs(length(read(v.normal))-1.) < .0001);
        assert(v.uv[0]>=0 && v.uv[0]<=65535 && v.uv[1]>=0 && v.uv[1]<=255);
        dyes.insert(int(v.uv[0])*256 + int(v.uv[1]));
    }
    assert(dyes.size() >= 7);
    assert(vertex(0).position[0] < -.74 && vertex(mesh.vertexCount-1).position[0] > .82);
    // No degenerate triangles, flipped caps or open seams.
    std::map<std::pair<uint32_t,uint32_t>, int> edges;
    for (int i=0; i<mesh.indexCount; i+=3) {
        const auto *ix = mesh.indices+i;
        const auto &a = vertex(ix[0]), &b = vertex(ix[1]), &c = vertex(ix[2]);
        const V3 face = cross(read(b.position)-read(a.position),read(c.position)-read(a.position));
        assert(length(face) > 1.e-8);
        assert(dot(face,read(a.normal)+read(b.normal)+read(c.normal)) > 0);
        for (int j=0; j<3; ++j) ++edges[{ix[j],ix[(j+1)%3]}];
    }
    for (auto &entry : edges)
        assert(entry.second == 1 && edges.at({entry.first.second,entry.first.first}) == 1);
    // Sweep an enclosing circle between adjacent cross-sections. The
    // higher end of the shaft needs to clear the lower rim of either eye.
    const int sides = tool == SCArtBrush ? 16 : 6;
    const auto position = [&](int j) { return read(vertex(j).position); };
    V3 prev = position(0);
    double prior = 0;
    for (int j=1; j < mesh.vertexCount-1; j+=sides) {
        V3 next;
        for (int k=0; k<sides; ++k) next = next + position(j+k)*(1./sides);
        double thick = 0;
        for (int k=0; k<sides; ++k) thick = std::max(thick,length(position(j+k)-next));
        const V3 edge = next-prev;
        for (int side=0; side<2; ++side) {
            const auto &rim = pet.mesh.parts[(pet.dog ? 7 : 6)+2*side];
            for (uint32_t k=0; k<rim.count; ++k) {
                const V3 d = read(points[pet.mesh.indices[rim.first+k]].position)-prev;
                const double t = std::clamp(dot(d,edge)/dot(edge,edge),0.,1.);
                eyeGap = std::min(eyeGap,length(d-edge*t)-std::max(thick,prior));
            }
        }
        prev = next;
        prior = thick;
    }
    // Radial bounds cover every yaw. Use the same camera and pivot as the
    // live pet, including at running speed and during a paw tap.
    for (auto clip : {SCIdle,SCWalk,SCRun,SCSit,SCLeft,SCRight,SCBoth,SCRise,SCLower,SCListen,
                      SCTiptoe,SCTrot,SCCanter,SCQuick,SCTailChase,SCPerk,SCDuck,SCGroove,SCWonder}) {
        for (int step=0; step<16; ++step) {
            SCPortrait p{};
            sc_model_portrait(&pet,clip,step/16.,0,108,&p);
            assert(p.boneCount==48);
            const auto &m=p.skin[5];
            const double cs=std::cos(p.elevation), sn=std::sin(p.elevation);
            for (int i=0; i<mesh.vertexCount; ++i) {
                const V3 point = read(vertex(i).position);
                const auto axis = [&](int k){return dot(read(m+k),point)+m[k+3];};
                const double x=axis(0), y=axis(4), z=axis(8);
                assert(std::isfinite(x+y+z));
                const double r = std::hypot(x,y);
                radius = std::max(radius,r);
                low = std::min(low,z*cs - r*sn);
                high = std::max(high,z*cs + r*sn);
            }
            ++poses;
        }
    }
    ++tools;
}
} // namespace

int main(int argc, char **argv) {
    assert(argc>1);
    sc_art_free(nullptr);
    for (int i=1; i<argc; ++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        const auto &body = m->mesh;
        SCMemeMesh result{};
        assert(!sc_art_make(nullptr,SCArtBrush,body.vertices,body.vertexCount,&result));
        assert(!sc_art_make(m.get(),SCArtBrush,nullptr,body.vertexCount,&result));
        assert(!sc_art_make(m.get(),SCArtBrush,body.vertices,body.vertexCount-1,&result));
        assert(!sc_art_make(m.get(),SCArtBrush,body.vertices,body.vertexCount,nullptr));
        for (int kind : {-1,0,3,255}) {
            result.vertexCount = 42;
            assert(!sc_art_make(m.get(),kind,body.vertices,body.vertexCount,&result));
            assert(!result.vertexCount && !result.vertices && !result.indices);
        }
        for (int k=0;k<=sc_look_count();++k) {
            if (k && std::strcmp(sc_look_info(k).base,m->name)) continue;
            std::vector<SCVertex> fitted;
            if (k) {
                fitted.resize(body.vertexCount);
                assert(sc_model_look(m.get(),k,-1,fitted.data(),body.vertexCount));
            }
            for (auto kind : {SCArtBrush, SCArtPencil})
                check(*m, k ? fitted.data() : body.vertices, kind);
        }
    }
    std::printf("%d bodies, %d fitted tools, %d poses at all yaws. Radius %.3f, vertical %.3f to %.3f.\n",
                argc-1,tools,poses,radius,low,high);
    std::printf("Minimum rest eye clearance %.4f.\n", eyeGap);
    std::fflush(stdout);
    assert(eyeGap>0);
    assert(radius < 2.38 && high < 4.76 * sc_pivot_y() && low > -4.76 * (1-sc_pivot_y()));
}
