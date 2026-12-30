// Standalone. Link the shared engine, run with Assets/Cats/*.cat.
#include "RoamMotion.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace shadow;
int total=0;
double lowest=99.,highest=0.,largestStep=0.,tailStep=0.,maxDelta=0.;
V3 joint(const SCModel &m,const SCPortrait &p,int i) {
    const auto a=m.rig.rest[i].at;
    const auto *q=p.skin[i];
    return {q[0]*a.x+q[1]*a.y+q[2]*a.z+q[3],
            q[4]*a.x+q[5]*a.y+q[6]*a.z+q[7],
            q[8]*a.x+q[9]*a.y+q[10]*a.z+q[11]};
}
SCRoamFrame cue(bool entering,double u,double side) {
    SCRoamFrame f{};
    f.size=108;f.anchor=f.ground={-728.125,39.25};
    f.move=entering?SCRoamDive:SCRoamEmerge;f.clip=entering?SCDuck:SCPeek;
    f.elapsed=u*(entering?2.55:2.15);f.age=3+f.elapsed;
    f.direction=side;
    f.yaw=side*(entering?1.48+.56*ramp(.391,.659,u):
                    -1.44+.62*wallpaper::bell(u,.19,.381,.565)+1.01*ramp(.566,.937,u));
    f.phase=entering?.035+.77*ramp(.062,.785,u):.16+.36*ramp(.093,.419,u)+.463*ramp(.432,.99,u);
    return f;
}
void assess(SCModel &m,bool entering,double sign) {
    auto *c=sc_create(421);
    sc_use_model(c,&m);
    const auto &r=m.rig;
    const int lead=(sign>0)==entering?1:0;
    const auto rest=m.at(SCDuck,0.,false);
    SCPortrait prior{};
    double hook=0.,hipFirst=0.,hipLast=0.,headEarly=0.,headLate=0.,opened=0.;
    double up[2]={},fore[2]={};
    for(int i=0;i<=240;++i) {
        const auto u=i/240.;
        auto f=cue(entering,u,sign);
        SCPortrait p{};
        sc_roam_pose(c,f,sc_defaults(),f.age,&p);
        assert(p.boneCount==r.count&&p.anchor.x==f.anchor.x&&p.anchor.y==f.anchor.y&&p.lift==0.);
        assert(std::abs(wrap(p.yaw-f.yaw))<.000001&&p.expressionClip==f.clip);
        for(int k=0;k<p.boneCount;++k)
            for(float v:p.skin[k]) assert(std::isfinite(v)&&std::abs(v)<9.);
        assert(length(joint(m,p,r.root)-r.rest[r.root].at)<.00001);
        for(int k=0;k<4;++k) {
            auto foot=joint(m,p,k<2?r.hand[k]:r.foot[k-2]);
            lowest=std::min(lowest,foot.z-(k<2?.169:.164));
        }
        const auto paper=sc_roam_paper(f);
        const auto dx=paper.dx;
        const auto projected=[&](int index) {
            const auto point=joint(m,p,index);
            return sign*(dx+(point.x*std::cos(p.yaw)-point.y*std::sin(p.yaw))*p.span/f.size);
        };
        const auto above=[&](int slot) {
            const auto v=joint(m,p,slot);
            return .38-paper.dy+((v.x*std::sin(p.yaw)+v.y*std::cos(p.yaw))*std::sin(p.elevation)
                    +v.z*std::cos(p.elevation))*p.span/f.size;
        };
        const V3 head=joint(m,p,r.head);
        if (entering) {
            // Pick up the lower corner on the floor, then draw it
            // diagonally upward and away from the edge before ducking.
            const auto d=.94-projected(r.hand[lead]);
            const auto v=above(r.hand[lead]);
            if (i==49) {
                assert(std::abs(d-.080)<.004 && std::abs(v-.274)<.015);
                assert(joint(m,p,r.hand[lead]).z<.21);
            }
            if (i>=44 && i<=79) {
                assert(std::abs(projected(r.hand[lead^1])-.555)<.003);
                assert(std::abs(joint(m,p,r.hand[lead^1]).z-.169)<.002);
            }
            if (i>=81 && i<=89) {
                assert(std::abs(d-.370)<.007 && std::abs(v-.55)<.012);
                assert(joint(m,p,r.hand[lead]).z>.69);
            }
            if (i>=103 && i<=115) {
                assert(head.z<.86 && joint(m,p,r.chest).z<.67);
                assert(joint(m,p,r.pelvis).z>joint(m,p,r.chest).z+.11);
            }
            if (i<=39) for (int j=0;j<2;++j) up[j]=std::max(up[j],joint(m,p,r.foot[j]).z);
            if (i==145 && m.tailLength==12) {
                // The last tuft trails the haunches after both front paws
                // have crossed, even on the tightly curled husky plume.
                assert(projected(r.tail[11])<projected(r.pelvis)-.15);
            }
        } else {
            if (i>=70 && i<=115) {
                const auto *face=p.skin[r.head];
                assert(std::abs(wrap(p.yaw+std::atan2(face[4],face[0])))<.15);
                assert(p.blink[0]<.16 && p.blink[1]<.16);
                assert(std::abs(projected(r.eye[0])-projected(r.eye[1]))>.08);
                assert(std::max(projected(r.eye[0]),projected(r.eye[1]))<.45);
            }
            // A long tail must emerge inside the opening. A raised
            // straight tail used to intersect the side and show a cut tip.
            if (u>=.49 && u<=.76) for(int j=0;j<m.tailLength;++j) {
                const double d=.94-projected(r.tail[j]);
                assert(d>.06);
                if (d<=.30) assert(above(r.tail[j])<.80);
            }
            if (i>=114 && i<=169)
                for(int j=0;j<2;++j) fore[j]=std::max(fore[j],joint(m,p,r.hand[j]).z);
        }
        highest=std::max(highest,head.z);
        if(i) {
            for(int k:{r.head,r.hand[0],r.hand[1],r.foot[0],r.foot[1],r.pelvis,r.chest})
                largestStep=std::max(largestStep,length(joint(m,p,k)-joint(m,prior,k)));
            const int tail=r.tail[std::max(0,m.tailLength-1)];
            if (tail>=0) tailStep=std::max(tailStep,length(joint(m,p,tail)-joint(m,prior,tail)));
        }
        if (i==81) hook=joint(m,p,r.hand[lead]).z-joint(m,p,r.hand[lead^1]).z;
        if (i==(entering?108:94)) {headEarly=head.z; hipFirst=joint(m,p,r.pelvis).z;opened=1.-p.blink[0];}
        if (i==190) {headLate=head.z;hipLast=joint(m,p,r.pelvis).z;}
        if (i%30==0) {
            SCPortrait again{};
            sc_roam_pose(c,f,sc_defaults(),f.age,&again);
            assert(std::memcmp(p.skin,again.skin,sizeof p.skin)==0);
            // An isolated seek and a continuous pass must agree at the same
            // instant. No dependency on an unobserved sub-frame or FPS.
            auto *isolated=sc_create(31);
            sc_use_model(isolated,&m);
            sc_roam_pose(isolated,f,sc_defaults(),f.age,&again);
            sc_destroy(isolated);
            for (int j=0;j<r.count;++j) for(int n=0;n<12;++n)
                maxDelta=std::max(maxDelta,std::abs(double(p.skin[j][n])-again.skin[j][n]));
            Pose posed=wallpaper::sample(m,f);
            V3 from{},origin{};
            for (int j=0;j<m.tailLength;++j) {
                assert(std::abs(length(posed.tail[j]-from)-length(rest.tail[j]-origin))<.00001);
                from=posed.tail[j];origin=rest.tail[j];
            }
            f.phase=1.-f.phase;
            Pose alt=wallpaper::sample(m,f);
            assert(std::memcmp(posed.values(),alt.values(),sizeof(Pose))==0);
        }
        prior=p;
        ++total;
    }
    if(entering) {
        assert(hook>.35&&headEarly<1.&&hipFirst>hipLast+.12);
        assert(std::min(up[0],up[1])>.27);
    } else {
        assert(opened>.84&&headEarly>1.20&&hipFirst<hipLast-.09&&headLate>1.16);
        assert(std::min(fore[0],fore[1])>.31);
    }
    sc_destroy(c);
}
} // namespace
int main(int argc,char **argv) {
    if(argc<2)return 2;
    for(int i=1;i<argc;++i) {
        auto m=SCModel::open(argv[i]);assert(m);
        for(double side:{-1.,1.}) for(bool entering:{true,false}) assess(*m,entering,side);
    }
    std::printf("%d bodies · %d poses · min sole %.6f · highest head %.4f · largest body step %.4f · tail step %.4f · seek error %.6f\n",
                argc-1,total,lowest,highest,largestStep,tailStep,maxDelta);
    assert(lowest>-.0121&&highest<2.&&largestStep<.09&&tailStep<.24&&maxDelta<.00001);
    return 0;
}
