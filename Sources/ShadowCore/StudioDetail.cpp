// Local, reversible sculpting for four-legged templates. The stored paint and
// bone addresses are unchanged. The only extra palette is for the detail kits.
#include "Model.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
using namespace shadow;
using shadow::detail::eased;

V3 read(const float *p) { return {p[0],p[1],p[2]}; }
void write(float *p,V3 a) {p[0]=float(a.x);p[1]=float(a.y);p[2]=float(a.z);}
bool range(int n,int low,int high) {return n>=low && n<=high;}

struct Ear {
    double low=9, high=-9;
    V3 top{},foot{},center{};
    int n=0;
    void sample(V3 p) {
        if (p.z>high) {high=p.z; top=p;}
        if (p.z<low) {low=p.z; foot=p;}
        center=center+p; ++n;
    }
    V3 adjust(V3 p,int shape,int len,int tilt) const {
        if (n<3 || high-low<.024) return p;
        const bool drop=low<1.48;
        const double sign=center.x<0?-1.:1.;
        const double vz=drop?-1.:1.;
        const V3 tip=drop?foot:top;
        const double extent=std::clamp(high-low,.14,1.0);
        const double t=std::clamp(1-vz*(tip.z-p.z)/extent,0.,1.);
        const double root=eased(-.22,.99,t);
        const double end=t*t*t;
        const double centerX=.78*center.x/n+.22*tip.x;
        const double width=p.x-centerX;
        // Side-to-side comb, size and tip fold are all continuous across
        // the root. An upside-down spaniel ear lengthens downwards.
        p.x+=sign*root*tilt*.0013;
        p.z+=vz*root*(.057+.137*extent)*len*.01;
        switch (shape) {
            case 1:
                p.x-=.47*root*width;
                p.z+=vz*(.047*root+.067*end);
                break;
            case 2:
                p.x+=width*root*.33;
                p.z-=vz*(.042*root+.15*extent*end);
                break;
            case 3:
                p.x+=sign*.055*root;
                p.y-=(.077+.134*extent)*eased(.25,.995,t);
                p.z-=vz*(.32*extent*root+.049*end);
                break;
            case 4:
                p.x+=sign*(.054*root+.125*t*t);
                p.z-=vz*.081*root;
                p.y+=.102*root;
                break;
        }
        return p;
    }
};

template<class F> void deform(SCVertex &v,F warp) {
    const auto p=read(v.position),dest=warp(p);
    if (dot(p-dest,p-dest)<1.e-18) return;
    constexpr double d=.0003;
    const V3 x=warp(p+V3{d,0,0})-warp(p-V3{d,0,0});
    const V3 y=warp(p+V3{0,d,0})-warp(p-V3{0,d,0});
    const V3 z=warp(p+V3{0,0,d})-warp(p-V3{0,0,d});
    auto normal=read(v.normal);
    auto n=cross(y,z)*normal.x+cross(z,x)*normal.y+cross(x,y)*normal.z;
    double l=length(n);
    if (l>1.e-13) write(v.normal,n*(1./l));
    write(v.position,dest);
}

int ear(const SCVertex &v,int side) {
    int weight=0;
    for (int j=0;j<4;++j) if (v.bones[j]==(side?12:7)) weight+=v.weights[j];
    return weight;
}

// Compose relative to the actual attachment transform. No mutation of
// shared head, jaw, ear or eye bones even for an animated muzzle.
void relative(SCPortrait &p,int joint,int parent,V3 base,V3 degrees,V3 delta) {
    const M3 r=matrix(turnBy(degrees.x,degrees.y,degrees.z));
    const V3 offset=base-r*base+delta;
    for (int i:{0,4,8}) {
        auto *q=p.skin[parent]+i;
        auto *a=p.skin[joint]+i;
        auto v=read(q);
        a[0]=float(dot(v,r.x));a[1]=float(dot(v,r.y));a[2]=float(dot(v,r.z));
        a[3]=float(q[3]+dot(v,offset));
    }
}
} // namespace

int32_t sc_detail_valid(SCStudioDetail a,const SCDecal *decals,int32_t n) {
    if (!range(n,0,SCDecalLimit) || (n && !decals)) return 0;
    for (int i:{a.eyeL,a.eyeR}) if (!range(i,0,5)) return 0;
    for (int i:{a.pupil,a.brow,a.earL,a.earR,a.hair}) if (!range(i,0,4)) return 0;
    for (int i:{a.lash,a.mane}) if (!range(i,0,3)) return 0;
    for (int i:{a.lengthL,a.lengthR,a.tiltL,a.tiltR}) if (!range(i,-100,100)) return 0;
    for (int i:{a.fur,a.earTufts,a.cheekTufts,a.bounce}) if (!range(i,0,100)) return 0;
    for (int i:{a.browColor,a.furColor,a.hairColor}) if (!range(i,-1,0xffffff)) return 0;
    for (int i=0;i<n;++i) {
        auto d=decals[i];
        if (!range(d.mount,1,4) || !range(d.shape,0,3) || !range(d.x,-100,100) ||
            !range(d.y,-100,100) || !range(d.size,20,160) || !range(d.color,0,0xffffff)) return 0;
    }
    return 1;
}

int32_t sc_detail_fit(const SCModel *m,SCStudioDetail d,SCVertex *v,int32_t count) {
    if (!m || !v || m->mesh.boneCount!=48 || m->mesh.vertices==v || count!=m->mesh.vertexCount ||
        count<3 || !sc_detail_valid(d,nullptr,0)) return 0;
    if (!(d.earL || d.earR || d.lengthL || d.lengthR || d.tiltL || d.tiltR || d.fur)) return 1;
    const bool gecko=m->species==SCSpeciesFerret && !std::strcmp(m->name,"Kiwi");
    Ear pair[2];
    for (int i=0;i<count;++i) {
        const auto &q=v[i];
        for (float x:q.position) if (!(std::abs(x)<20)) return 0;
        for (float x:q.normal) if (!std::isfinite(x)) return 0;
        for (int j:{0,1}) if (ear(q,j)>95) pair[j].sample(read(q.position));
    }
    for (int i=0;i<count;++i) {
        auto &q=v[i];
        int b=q.bones[0];
        if (b<1 || b>12 || b==6 || (b>=8 && b<=11)) continue;
        int j=q.position[0]<0;
        const double w=eased(0,186,ear(q,j)),amount=d.fur*.01;
        if (!w && (!d.fur || b>5)) continue;
        deform(q,[&](V3 a) {
            const auto p=a;
            if (w>0) {
                V3 target=pair[j].adjust(p,j?d.earR:d.earL,j?d.lengthR:d.lengthL,j?d.tiltR:d.tiltL);
                a=a+(target-p)*w;
            }
            if (amount>0) {
                double x=std::abs(p.x), side=p.x<0?-1:1;
                if (b<=4) {
                    // Soft flanks and a feathered bib. Stay above all paw guides.
                    double chest=eased(.29,.66,p.z)*eased(1.37,.89,p.z);
                    double wisp=.045+.014*std::cos(19*p.z-5*p.y+3*x);
                    a.x+=side*chest*eased(.075,.304,x)*amount*wisp;
                    a.y-=chest*eased(-.17,-.72,p.y)*amount*.064;
                } else if (b==5) {
                    double cheek=eased(.425,.64,x)*eased(1.01,1.34,p.z)*eased(1.88,1.64,p.z);
                    // Kiwi's large inlaid eyes wrap around the temples.
                    // Keep the extra fur behind the fitted socket.
                    if (gecko) cheek*=eased(-.926,-.664,p.y);
                    a.x+=side*cheek*amount*(.063+.015*std::cos(22*p.z+4*p.y));
                    a.z-=cheek*amount*.031;
                }
            }
            return a;
        });
    }
    return 1;
}

void sc_detail_pose(const SCModel *m,SCStudioDetail d,SCPortrait *p) {
    if (!m || !p || p->boneCount<48 || p->boneCount>SCBoneLimit ||
        !sc_detail_valid(d,nullptr,0) || !std::isfinite(p->expressionPhase)) return;
    const auto clip=p->expressionClip;
    const double t=std::clamp(p->expressionPhase,0.,1.);
    const bool run=clip==SCRun || clip==SCCanter || clip==SCYarn;
    const bool step=clip==SCWalk || clip==SCTrot || clip==SCTiptoe;
    const bool leap=clip==SCSpin || clip==SCGroove || clip==SCPounce || clip==SCStretch;
    const bool rest=clip==SCSleep || clip==SCDream;
    const double joy=std::clamp(double(p->face.joy),0.,1.);
    for (int j:{0,1}) {
        const double side=j?-1.:1.;
        double blink=std::clamp(double(p->blink[j]),0.,1.);
        const double lift=joy*.019-blink*.013-.010*p->face.pupil;
        relative(*p,49+j,5,{side*.25,-1.13,1.64},{0,side*(-3*joy+blink*4),0},{0,-.004,lift});
        // Lashes follow the opening even when the eyes are drawn on fur.
        const auto *matrix=p->skin[5];
        auto *line=p->skin[51+j];
        for (int k:{0,4,8}) {
            for (int c=0;c<3;++c) line[k+c]=matrix[k+c];
            line[k+3]=float(matrix[k+3]+matrix[k+1]*.072*blink-matrix[k+2]*.095*blink);
        }
    }
    // Steady-state response of a damped spring to periodic base acceleration.
    // This is phase-locked to the animation (including seek, reverse and pauses)
    // rather than integrated on a second wall clock.
    constexpr double tau=6.283185307179586;
    const double strength=run?1.:step?.63:leap?.90:rest?.022:.16;
    const double f=run?2.8:step?1.68:leap?2.26:rest?.34:.71;
    auto spring=[&](double stiffness,double damp,double harmonic,double offset) {
        const double ratio=harmonic*f/stiffness;
        const double a=1.-ratio*ratio,b=2*damp*ratio;
        const double shift=std::atan2(b,a);
        return strength*std::sin(t*tau*harmonic+offset-shift)/std::max(.64,std::hypot(a,b));
    };
    double roll=spring(3.2,.46,1.,0.), bob=spring(5.1,.39,2.,.36);
    // Body tilt and paw lift add gravity and acceleration cues on transitions.
    const auto *head=p->skin[5];
    double tilt=std::clamp(double(head[8]),-.5,.5);
    double sway=d.bounce*.01;
    double motion=sway*(roll+tilt);
    double vertical=sway*(bob+.34*std::clamp(p->lift,0.,1.));
    relative(*p,53,5,{0,-.79,1.99},{4*bob,-4*roll,2*roll},{0,0,.017*bob});
    relative(*p,54,5,{0,-.72,1.40},{2.5*bob,-1.7*roll,0},{0,0,.012*bob});
    relative(*p,55,5,{0,-.80,1.96},{5*vertical,5*motion,0},{0,0,.019*vertical});
    relative(*p,56,5,{0,-1.24,1.45},{1.1*vertical,1.8*motion,0},{0,0,.009*vertical});
    relative(*p,57,3,{0,-.83,.82},{-14*vertical,-16*motion,0},{0,-.009*std::abs(vertical),0});
    relative(*p,58,2,{0,.18,1.12},{6*vertical,5*motion,2*motion},{0,0,.014*vertical});
    p->boneCount=std::max(p->boneCount,59);
}
