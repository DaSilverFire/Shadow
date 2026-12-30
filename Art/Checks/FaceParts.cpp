// Exercise the interchangeable features against the real catalog, not a
// single reference skull. Link with ShadowCore and pass Assets/Cats/*.cat.
#include "Model.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace {
using shadow::V3;
using shadow::dot;
using shadow::length;
using shadow::cross;
const char *name="";
int test=0, builds=0, drawings=0, live=0, rejects=0;
double smallestArea=1, lowestDrop=1, highestLift=0;

void check(bool ok,const char *why) {
    if (ok) return;
    std::fprintf(stderr,"FaceParts failed on %s case %d: %s\n",name,test,why);
    std::exit(1);
}
V3 at(const float *p) { return {p[0],p[1],p[2]}; }
V3 project(const SCPortrait &p,int bone,V3 v) {
    const float *m=p.skin[bone];
    return {dot(at(m),v)+m[3],dot(at(m+4),v)+m[7],dot(at(m+8),v)+m[11]};
}
V3 skinned(const SCPortrait &p,const SCVertex &v) {
    V3 point{};
    for (int i=0;i<4;++i) if (v.weights[i]) {
        check(v.bones[i]<p.boneCount,"joint missing from drawing");
        point=point+project(p,v.bones[i],at(v.position))*(v.weights[i]/255.);
    }
    return point;
}
SCPoint screen(const SCPortrait &p,V3 v) {
    const double s=std::sin(p.yaw),c=std::cos(p.yaw);
    return {p.span*(v.x*c-v.y*s),-p.span*((v.x*s+v.y*c)*std::sin(p.elevation)+v.z*std::cos(p.elevation))};
}

struct Kit {
    SCMemeMesh mesh{};
    std::unique_ptr<SCFaceKit,decltype(&sc_face_free)> handle;
    Kit(const SCModel &m,SCFaceParts s,const SCVertex *v,int count)
        : handle(sc_face_make(&m,s,v,count,&mesh),sc_face_free) {
        check(handle && mesh.vertices && mesh.indices,"empty feature kit");
        check(mesh.vertexCount>=3 && mesh.vertexCount<6000 && mesh.indexCount>0 &&
              mesh.indexCount%3==0 && mesh.indexCount<36000,"mesh size");
        ++builds;
    }
};

void topology(const SCMemeMesh &mesh,SCFaceParts style) {
    std::array<int,49> usage{};
    for (int j=0;j<mesh.vertexCount;++j) {
        const auto &v=mesh.vertices[j];
        const auto xyz=at(v.position);
        check(std::abs(xyz.x)<.8 && xyz.y<-.65 && xyz.y>-2.1 &&
              xyz.z>.94 && xyz.z<1.9,"feature outside head");
        check(std::abs(length(at(v.normal))-1.)<.0001,"normal");
        check(v.uv[0]>=0 && v.uv[0]<=65535 && v.uv[1]>=0 && v.uv[1]<=255,"invalid dye");
        int total=0;
        for (int i=0;i<4;++i) {
            check(v.bones[i]<=48,"bad joint");
            total+=v.weights[i];
            usage[v.bones[i]]+=v.weights[i];
        }
        check(total==255,"weights");
    }
    for (int eye:{8,9,11,13,14,16})
        check(bool(usage[eye])==(style.eyes>0),"eye, pupil or lid attached incorrectly");
    check(bool(usage[6])==(style.mouth>0) && bool(usage[48])==(style.mouth>0),"jaw assignment");
    for (int i=0;i<mesh.indexCount;i+=3) {
        const auto *tri=mesh.indices+i;
        for (int j=0;j<3;++j) check(tri[j]<uint32_t(mesh.vertexCount),"index");
        const auto point=[&](int n) { return at(mesh.vertices[tri[n]].position); };
        const auto area=length(cross(point(1)-point(0),point(2)-point(0)));
        smallestArea=std::min(smallestArea,area);
        check(area>1.e-11,"collapsed triangle");
    }
}

void draw(const SCModel &m,SCFaceParts s,const SCMemeMesh &mesh,SCPortrait p,bool actual=false) {
    check(p.boneCount==48 && p.span>0,"template pose");
    sc_creator_face_pose(&m,s.sculpt,&p);
    sc_shape_head(&m,28,-18,&p);
    const auto initial=p;
    sc_face_pose(&m,s,&p);
    check(p.boneCount==(s.mouth>0?49:48),"drawing slot count");
    for (int i=0;i<48;++i) {
        if (s.mouth>0 && i==6) continue;
        if (s.eyes>0 && (i==8 || i==9 || i==11 || i==13 || i==14 || i==16)) continue;
        check(std::memcmp(p.skin[i],initial.skin[i],sizeof p.skin[i])==0,"unselected bone modified");
    }
    check(p.span==initial.span && p.anchor.x==initial.anchor.x && p.anchor.y==initial.anchor.y &&
          p.head.x==initial.head.x && p.head.y==initial.head.y,"anchor or camera moved");
    for (int j=0;j<mesh.vertexCount;j+=13) {
        const auto q=screen(p,skinned(p,mesh.vertices[j]));
        check(std::isfinite(q.x+q.y) && std::hypot(q.x-p.head.x,q.y-p.head.y)<p.span*1.8,"projection");
    }
    if (actual) ++live;
    ++drawings;
}

void expression(const SCModel &m,SCFaceParts s,const SCMemeMesh &mesh) {
    SCPortrait open{};
    sc_model_portrait(&m,SCIdle,.065,0.,135,&open);
    sc_creator_face_pose(&m,s.sculpt,&open);
    auto closed=open;
    open.face.jaw=1;
    closed.face.jaw=0;
    sc_face_pose(&m,s,&open);
    sc_face_pose(&m,s,&closed);
    const V3 up{open.skin[5][2],open.skin[5][6],open.skin[5][10]};
    double far=0,high=-10,low=10;
    for (int j=0;j<mesh.vertexCount;++j) {
        const auto &v=mesh.vertices[j];
        const double drop=dot(up,skinned(closed,v)-skinned(open,v))/dot(up,up);
        if (v.bones[1]==6) {
            far=std::max(far,drop);
            if (s.mouth==3 && std::abs(v.position[0])<.004) {
                // No permanent ivory tooth strip or dangling tongue at rest.
                check(!(v.uv[0]==0xfff6 && v.uv[1]==0xe3),"tooth strip in resting grin");
                high=std::max(high,double(v.position[2]));
                low=std::min(low,double(v.position[2]));
            }
        } else check(std::abs(drop)<.0001,"voice moved the nose or eyes");
    }
    if (s.mouth>0) {
        lowestDrop=std::min(lowestDrop,far);
        highestLift=std::max(highestLift,far);
        check(far>.04 && far<.12,"mouth did not articulate");
    }
    if (s.mouth==3) {
        check(high>low && high-low<.030,"grin still open at rest");
        if (m.dog) check(far>.10,"panting tongue failed to extend");
    }
    if (s.eyes>0) {
        SCPortrait asleep{};
        sc_model_portrait(&m,SCSleep,.5,0.,135,&asleep);
        sc_creator_face_pose(&m,s.sculpt,&asleep);
        sc_face_pose(&m,s,&asleep);
        for (int j:{8,13}) {
            const V3 face{asleep.skin[5][1],asleep.skin[5][5],asleep.skin[5][9]};
            const V3 eye{j==8?.27:-.27,-1.2,1.44};
            const auto into=project(asleep,j,eye)-project(asleep,5,eye);
            check(dot(into,face)/dot(face,face)>.088,"sleeping iris remained in front");
            check(std::memcmp(asleep.skin[j+3],asleep.skin[5],sizeof asleep.skin[5])==0,
                  "closed lid left the skin");
        }
    }
}

void reject(const SCModel &m,SCFaceParts s,const SCVertex *v,int count) {
    SCMemeMesh out{};
    out.vertexCount=1;
    check(sc_face_make(&m,s,v,count,&out)==nullptr && !out.vertices && !out.indices &&
          out.indexCount==0 && out.vertexCount==0,"invalid feature request");
    ++rejects;
}

// Eye centres stay on the original iris even on heads with a steep temple.
// Test the live editor's mixed sockets and locks independently: other parts
// must not hide an empty ear-tuft kit.
void lateral(const SCModel &m,const std::vector<SCVertex> &base) {
    if (std::strcmp(m.name,"Kiwi") && std::strcmp(m.name,"Shelly")) return;
    const auto n=m.mesh.vertexCount;
    for (int d:{0,-100,100}) {
        SCCreatorFace sculpt{d,d,d,d,d,d,d,d,d};
        const auto fit=sc_creator_face_fit(&m,sculpt);
        auto v=base;
        check(sc_creator_face(&m,sculpt,v.data(),n),"lateral sculpt");
        SCStudioDetail detail{};
        detail.fur=d>0 ? 100:0;
        check(sc_detail_fit(&m,detail,v.data(),n),"temple fur");
        SCPortrait p{};
        sc_model_portrait(&m,SCIdle,.07,.72,135,&p);
        sc_creator_face_pose(&m,sculpt,&p);
        SCFacePoints points{};
        check(sc_creator_face_points(&m,v.data(),n,&p,&points),"missing lateral handles");
        for (int shape=0;shape<=6;++shape) {
            test=4000+shape*300+d;
            SCFaceParts style{0,0,0,-1,-1,-1,-1,sculpt};
            auto cut=detail;
            if (!shape) cut.earTufts=80;
            else if (shape==6) { cut.brow=3; cut.lash=2; }
            else { style.eyes=1; cut.eyeL=shape; cut.eyeR=6-shape; cut.pupil=shape%5; }
            SCMemeMesh mesh{};
            std::unique_ptr<SCFaceKit,decltype(&sc_face_free)> kit(
                sc_detail_face(&m,style,cut,v.data(),n,&mesh),sc_face_free);
            check(kit && mesh.vertexCount>0 && mesh.indexCount>0,"empty lateral kit");
            ++builds;
            if (style.eyes) {
                topology(mesh,style);
                expression(m,style,mesh);
                bool seen[2]{};
                for (int k=0;k<mesh.vertexCount;++k) {
                    const auto &q=mesh.vertices[k];
                    const auto bone=q.bones[0];
                    if (bone!=8 && bone!=13) continue;
                    const int i=bone==13;
                    const auto position=at(q.position);
                    if (std::abs(std::abs(position.x)-fit.eyeX)>.0001 ||
                        std::abs(position.z-fit.eyeZ)>.0001) continue;
                    const auto pt=screen(p,skinned(p,q));
                    seen[i]|=std::hypot(pt.x-points.eyes[i].x,pt.y-points.eyes[i].y)<p.span*.085;
                }
                check(seen[0] && seen[1],"cap centre left the iris handle");
            } else {
                auto stock=p;
                sc_face_pose(&m,style,&stock);
                check(!std::memcmp(p.skin,stock.skin,sizeof p.skin),"locks changed natural blink");
                sc_detail_pose(&m,cut,&stock);
                bool seen[2]{};
                for (int k=0;k<mesh.vertexCount;++k) {
                    const auto &q=mesh.vertices[k];
                    if (!shape) check(q.bones[0]==5,"tuft attached to absent ear");
                    const auto pt=screen(stock,skinned(stock,q));
                    check(std::isfinite(pt.x+pt.y),"lock projection");
                    const int i=q.position[0]<0;
                    const auto target=shape ? points.eyes[i] : points.ears[i];
                    seen[i]|=std::hypot(pt.x-target.x,pt.y-target.y)<p.span*(shape?.24:.10);
                }
                check(seen[0] && seen[1],"locks missed one side");
            }
        }
    }
}

void verify(const char *file) {
    name=file;
    auto m=SCModel::open(file);
    check(bool(m),"model open");
    const int n=m->mesh.vertexCount;
    const SCVertex *base=m->mesh.vertices;
    std::vector<SCVertex> original(base,base+n);
    SCFaceParts plain{0,0,0,-1,-1,-1,-1,{}};
    lateral(*m,original);
    reject(*m,plain,base,n);
    reject(*m,{-1,-1,-1,-1,-1,-1,-1,{}},base,n);
    reject(*m,{1,0,4,-1,-1,-1,-1,{}},base,n);
    reject(*m,{1,0,0,0x1000000,-1,-1,-1,{}},base,n);
    reject(*m,{0,-2,2,-1,-1,-1,-1,{}},base,n);
    reject(*m,{1,1,1,-1,-1,-1,-1,{}},base,n-1);
    SCPortrait idle{};
    sc_model_portrait(m.get(),SCIdle,.2,0,136,&idle);
    auto unchanged=idle;
    sc_face_pose(m.get(),plain,&unchanged);
    check(std::memcmp(idle.skin,unchanged.skin,sizeof idle.skin)==0,"changed original face");
    for (int kind=1;kind<=3;++kind) for (int d:{0,-100,100}) {
        test=kind*1000+d;
        auto fitted=original;
        const SCCreatorFace f{d,d,d,d,d,d,d,d,d};
        SCFaceParts s{kind,kind,kind,-1,-1,-1,-1,f};
        if (d>0) { s.iris=0x4ac5d6; s.otherIris=0xe2a448; s.noseTint=0x8e3051; s.mouthTint=0x682342; }
        check(sc_creator_face(m.get(),f,fitted.data(),n),"face sculpt");
        Kit owner(*m,s,fitted.data(),n);
        topology(owner.mesh,s);
        expression(*m,s,owner.mesh);
        for (int clip:{SCIdle,SCMeow,SCYawn,SCSleep})
            for (double yaw:{-1.38,-.58,0.,.58,1.38}) {
                SCPortrait p{};
                sc_model_portrait(m.get(),clip,clip==SCIdle?.05:.41,yaw,135,&p);
                draw(*m,s,owner.mesh,p);
            }
    }
    for (auto s:{SCFaceParts{1,0,-1,-1,-1,-1,-1,{}},SCFaceParts{-1,2,0,-1,-1,-1,-1,{}},
                SCFaceParts{0,-1,3,-1,-1,-1,-1,{}},SCFaceParts{3,1,2,-1,-1,-1,-1,{}}}) {
        Kit owner(*m,s,nullptr,0);
        topology(owner.mesh,s);
        draw(*m,s,owner.mesh,idle);
    }
    auto engine=sc_create(41);
    check(engine!=nullptr,"engine");
    sc_use_model(engine,m.get());
    const SCFaceParts s{2,1,3,-1,-1,-1,-1,{}};
    Kit kit(*m,s,nullptr,0);
    const auto options=sc_defaults();
    for (int frame=0;frame<24;++frame) {
        sc_act(engine,options,frame<8?SCIdle:frame<16?SCMeow:SCSleep,
               double(frame%8)/8.,{400,360},-1.+frame/12.,2.+frame/60.);
        SCPortrait p{};
        sc_portrait(engine,&p);
        draw(*m,s,kit.mesh,p,true);
    }
    sc_destroy(engine);
    check(!std::memcmp(original.data(),base,n*sizeof(SCVertex)),"source edits escaped the kit");
}
} // namespace

int main(int argc,char **argv) {
    if (argc<2) return 2;
    for (int i=1;i<argc;++i) verify(argv[i]);
    sc_face_free(nullptr);
    std::printf("FaceParts PASS %d pets, %d builds, %d posed frames (%d live), %d rejected requests. "
                "Min area %.8g, jaw travel %.4f to %.4f.\n",
                argc-1,builds,drawings,live,rejects,smallestArea,lowestDrop,highestLift);
}
