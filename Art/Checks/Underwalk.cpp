// Standalone. Link ShadowCore and pass Assets/Cats/*.cat on the command line.
#include "Underwalk.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
using namespace shadow;
long long vertices=0;
int samples=0,planted=0;
double slide=0,minimum=10,maximum=-10,left=10,right=-10,floorZ=10;

struct Projection {
    const SCPortrait &p;
    double c,s,ca,sa;
    explicit Projection(const SCPortrait &v):p(v),c(std::cos(v.yaw)),s(std::sin(v.yaw)),
        ca(std::cos(v.elevation)),sa(std::sin(v.elevation)) {}
    V3 skin(int b,V3 v) const {
        const float *q=p.skin[b];
        return {q[0]*v.x+q[1]*v.y+q[2]*v.z+q[3],q[4]*v.x+q[5]*v.y+q[6]*v.z+q[7],
                q[8]*v.x+q[9]*v.y+q[10]*v.z+q[11]};
    }
    SCPoint project(V3 v) const {
        return {p.span*(c*v.x-s*v.y),p.anchor.y-p.span*(ca*v.z+sa*(s*v.x+c*v.y))};
    }
    void bounds(const SCMesh &mesh) const {
        for(int i=0;i<mesh.vertexCount;++i) {
            const auto &a=mesh.vertices[i];
            V3 v{};
            for(int j=0;j<4 && a.weights[j];++j)
                v=v+skin(a.bones[j],{a.position[0],a.position[1],a.position[2]})*(a.weights[j]/255.);
            const auto q=project(v);
            assert(q.x> -1.12 && q.x<1.12 && q.y> -1.12 && q.y<.345);
            assert(v.z>-.012);
            floorZ=std::min(floorZ,v.z);
            left=std::min(left,q.x);right=std::max(right,q.x);
            minimum=std::min(minimum,q.y);maximum=std::max(maximum,q.y);
            ++vertices;
        }
    }
};

SCPortrait pose(const SCModel &m,SCRoamFrame f) {
    SCPortrait p{};
    const bool valid=underwalk::sample(m,f,p);
    assert(valid && p.boneCount==m.rig.count && p.boneCount==48);
    assert(p.span>.30 && p.span<.45 && p.anchor.x==0 && p.anchor.y==.165);
    assert(p.elevation>.10 && p.elevation<.40 && std::abs(p.yaw)<1.57);
    for(int i=0;i<p.boneCount;++i)
        for(auto v:p.skin[i]) assert(std::isfinite(v) && std::abs(v)<9);
    ++samples;
    return p;
}

// Gauge actual transformed wrists, not the step generator's desired points.
// Include a seam at zero, through a whole stride and the next touchdown.
void walk(const SCModel &m,double direction) {
    constexpr int frames=192;
    const auto &r=m.rig;
    SCRoamFrame f{};f.direction=direction;f.size=113;f.move=SCRoamUnder;
    SCPoint last[4]{};
    bool bearing[4]{};
    int stance[4]{},raises[4]{};
    double lift[4]{};
    for(int i=0;i<=frames;i++) {
        const double cycles=double(i)/frames-.151;
        f.age=f.elapsed=3.+cycles*.66;
        f.beat=tau*cycles;
        const SCPortrait p=pose(m,f);
        const Projection cam(p);
        assert(p.head.x*direction>.14 && p.head.y<-.25);
        for(int k=0;k<4;++k) {
            const int bone=k<2?r.hand[k]:r.foot[k-2];
            const auto joint=cam.skin(bone,r.rest[bone].at);
            auto screen=cam.project(joint);
            screen.x+=direction*.88*cycles;
            const double height=joint.z-(k<2?.169:.164);
            lift[k]=std::max(lift[k],height);
            assert(height>-.00001);
            const bool down=height<.000001;
            if (i>0 && down && bearing[k]) {
                slide=std::max(slide,std::hypot(screen.x-last[k].x,screen.y-last[k].y));
                ++planted;
            }
            if(i>0 && !down && bearing[k]) ++raises[k];
            if(down) ++stance[k];
            last[k]=screen;bearing[k]=down;
        }
        if(i%48==0) {
            auto replay=f;
            replay.size=293;replay.anchor={-838.2,416.25};replay.phase=.99;
            const auto q=pose(m,replay);
            assert(std::memcmp(q.skin,p.skin,sizeof p.skin)==0 && q.span==p.span);
            cam.bounds(m.mesh);
        }
    }
    const bool quick=m.species==SCSpeciesHamster || m.species==SCSpeciesGuineaPig;
    for(int k=0;k<4;++k) {
        assert(stance[k]>frames*.31 && stance[k]<frames*.62);
        assert(lift[k]>.18 && lift[k]<.50 && raises[k]==(quick?2:1));
    }
}

// The first and last half strides meet the main travel path at the same
// sample time. A different backing clip or anchor must not disturb a foot.
void joins(const SCModel &m,double direction) {
    for(int move:{SCRoamDive,SCRoamEmerge}) {
        SCRoamFrame f{};
        f.move=move;f.direction=direction;f.size=87;f.age=149.27;
        f.beat=move==SCRoamDive?0.:37.81;
        f.elapsed=move==SCRoamDive?2.55:0.;
        auto p=pose(m,f);
        auto g=f;g.move=SCRoamUnder;
        const auto q=pose(m,g);
        assert(std::memcmp(q.skin,p.skin,sizeof p.skin)==0);
        f.elapsed=move==SCRoamDive?1.65:.72;
        f.beat+=(move==SCRoamDive?-.412:.481)*tau/.88;
        p=pose(m,f);
        Projection(p).bounds(m.mesh);
    }
}

void turn(const SCModel &m) {
    SCRoamFrame f{};f.move=SCRoamUnder;f.size=100;f.beat=.56;f.age=4.;
    SCPortrait prior{};
    for(int j=0;j<=128;++j) {
        f.direction=1.-j/64.;
        const auto p=pose(m,f);
        if(j%32==0) Projection(p).bounds(m.mesh);
        if(j) for(int k=0;k<p.boneCount;++k) for(int n=0;n<12;++n)
            assert(std::abs(p.skin[k][n]-prior.skin[k][n])<.38);
        prior=p;
    }
    f.direction=std::numeric_limits<double>::quiet_NaN();
    assert(!underwalk::sample(m,f,prior) && prior.boneCount==0);
    f.direction=1.;f.beat=std::numeric_limits<double>::infinity();
    assert(!underwalk::sample(m,f,prior) && prior.boneCount==0);
}
} // namespace
int main(int argc,char **argv) {
    if(argc<2) return 2;
    for(int i=1;i<argc;++i) {
        auto m=SCModel::open(argv[i]);assert(m);
        for(double direction:{-1.,1.}) {walk(*m,direction);joins(*m,direction);}
        turn(*m);
    }
    assert(slide<.000004);
    std::printf("%d bodies, %d poses, %d planted samples, max slide %.8f, %lld vertices, "
                "x [%.4f, %.4f], y [%.4f, %.4f], floor %.5f\n",
                argc-1,samples,planted,slide,vertices,left,right,minimum,maximum,floorZ);
    return 0;
}
