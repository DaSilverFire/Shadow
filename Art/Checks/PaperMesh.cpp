// Host-independent checks of the actual paper imprint. Run from the project root.
// c++ -std=c++17 -O3 -I Sources/ShadowCore/include -I Sources/ShadowCore Sources/ShadowCore/{Atlas,Model,PaperMesh}.cpp Art/Checks/PaperMesh.cpp -o /tmp/paper-mesh
// /tmp/paper-mesh Assets/Cats/*.cat
// /tmp/paper-mesh --sheet /tmp/profile.ppm Assets/Cats/{Shadow,Fifi,Flynn,Biscuit,Clover}.cat
#include "ShadowCore.h"
#include "Model.hpp"
#include "Underwalk.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <limits>
#include <memory>
#include <vector>

namespace {
constexpr int w=384,h=320,pixels=w*h;
constexpr double tau=6.283185307179586;
using Map=std::array<uint8_t,pixels>;
using Paper=std::unique_ptr<SCPaperMesh,decltype(&sc_paper_mesh_free)>;
const char *modelName="initialization";
int checks=0,frames=0,inspected=0,margin=w,minArea=pixels,maxY=0,maxMiss=0;
uint64_t projected=0;
double totalUs=0.,turnChange=0.;
#define CHECK(expr) do { ++checks; if (!(expr)) { \
    std::fprintf(stderr,"PaperMesh line %d, %s, draw %d: %s\n",__LINE__,modelName,frames,#expr);\
    std::exit(1); } } while(0)

SCRoamFrame motion(double beat,double heading,double age=0.) {
    SCRoamFrame f{};
    f.move=SCRoamUnder;
    f.size=112;
    f.age=age;
    f.pace=2.15*f.size;
    f.beat=beat;
    f.direction=heading;
    return f;
}

void draw(SCPaperMesh *paper,SCRoamFrame f,Map &out) {
    const auto t=std::clock();
    int ok=sc_paper_mesh_draw(paper,f,out.data(),pixels);
    totalUs+=double(std::clock()-t)*(1e6/CLOCKS_PER_SEC);
    ++frames;
    CHECK(ok==1);
}

void guards(SCModel &m,SCPaperMesh *paper) {
    static std::array<uint8_t,pixels+2> guard;
    guard.fill(0xbb);
    auto p=guard.data()+1;
    auto f=motion(0.,1.);
    CHECK(!sc_paper_mesh_draw(nullptr,f,p,pixels));
    CHECK(!sc_paper_mesh_draw(paper,f,nullptr,pixels));
    CHECK(!sc_paper_mesh_draw(paper,f,p,pixels-1));
    CHECK(!sc_paper_mesh_draw(paper,f,p,-1));
    for(auto key:{&SCRoamFrame::age,&SCRoamFrame::size,&SCRoamFrame::direction,
                  &SCRoamFrame::beat,&SCRoamFrame::elapsed,&SCRoamFrame::pace}) {
        auto bad=f;
        bad.*key=std::numeric_limits<double>::quiet_NaN();
        CHECK(!sc_paper_mesh_draw(paper,bad,p,pixels));
        bad.*key=std::numeric_limits<double>::infinity();
        CHECK(!sc_paper_mesh_draw(paper,bad,p,pixels));
    }
    f.size=0.;
    CHECK(!sc_paper_mesh_draw(paper,f,p,pixels));
    CHECK(std::all_of(guard.begin(),guard.end(),[](uint8_t c){return c==0xbb;}));
    CHECK(sc_paper_mesh_draw(paper,motion(0.,1.),p,pixels));
    CHECK(guard.front()==0xbb && guard.back()==0xbb);

    // Only the local test object is changed. No model file is ever written.
    const auto mesh=m.mesh;
    m.mesh.boneCount=47;
    CHECK(!sc_paper_mesh_make(&m,&m));
    m.mesh=mesh;
    m.mesh.indexCount=1;
    CHECK(!sc_paper_mesh_make(&m,&m));
    m.mesh=mesh;
    std::vector<SCPart> parts(mesh.parts,mesh.parts+mesh.partCount);
    m.mesh.parts=parts.data();
    parts[0].count=std::numeric_limits<uint32_t>::max();
    CHECK(!sc_paper_mesh_make(&m,&m));
    m.mesh=mesh;
    std::vector<SCVertex> v(mesh.vertices,mesh.vertices+mesh.vertexCount);
    m.mesh.vertices=v.data();
    const unsigned i=mesh.indices[mesh.parts[0].first];
    v[i].position[0]=std::numeric_limits<float>::quiet_NaN();
    CHECK(!sc_paper_mesh_make(&m,&m));
    v[i]=mesh.vertices[i];
    std::fill_n(v[i].weights,4,0);
    CHECK(!sc_paper_mesh_make(&m,&m));
    v[i]=mesh.vertices[i];
    std::fill_n(v[i].bones,4,255);
    CHECK(!sc_paper_mesh_make(&m,&m));
    v[i]=mesh.vertices[i];
    if(mesh.partCount>1 && mesh.parts[1].paint==0 && mesh.parts[1].count) {
        v[mesh.indices[mesh.parts[1].first]].position[0]=-11.f;
        CHECK(!sc_paper_mesh_make(&m,&m));
    }
    m.mesh=mesh;
}

// Exact, independent skinning without the production vertex coalescing or
// rasterizer. Every exterior point, including an occluded point, projects
// into or next to the raised silhouette. This catches lost extremities even
// if the remaining image is still one connected component.
std::vector<const SCVertex *> shell(const SCMesh &m) {
    std::vector<const SCVertex *> result;
    std::vector<char> used(m.vertexCount);
    for(int i=0;i<m.partCount;++i) {
        const auto &part=m.parts[i];
        if(part.paint) continue;
        for(unsigned k=0;k<part.count;++k) {
            const auto v=m.indices[part.first+k];
            if(!used[v]) {
                used[v]=1;
                result.push_back(m.vertices+v);
            }
        }
    }
    CHECK(!result.empty());
    return result;
}

void compare(const Map &map,const std::vector<const SCVertex *> &points,
             const SCModel &actor,SCRoamFrame f) {
    SCPortrait pose{};
    CHECK(shadow::underwalk::sample(actor,f,pose));
    const double c=std::cos(pose.yaw),s=std::sin(pose.yaw);
    const double ce=std::cos(pose.elevation),se=std::sin(pose.elevation);
    for(const auto *v:points) {
        double pos[3]={};
        for(int j=0;j<4;++j) if(v->weights[j]) {
            const auto &bone=pose.skin[v->bones[j]];
            for(int axis=0;axis<3;++axis) {
                const float *row=bone+4*axis;
                pos[axis]+=(v->weights[j]/255.)*(row[0]*v->position[0]+row[1]*v->position[1]+
                                                  row[2]*v->position[2]+row[3]);
            }
        }
        const int x=int(192.+160.*(pose.anchor.x+pose.span*(pos[0]*c-pos[1]*s)));
        const int y=int(192.+160.*(pose.anchor.y-pose.span*(pos[2]*ce+(pos[0]*s+pos[1]*c)*se)));
        ++projected;
        CHECK(x>=8 && y>=8 && x<w-8 && y<h-8);
        if(map[y*w+x]>=13) continue;
        int distance=9;
        for(int b=-8;b<=8;++b) for(int a=-8;a<=8;++a)
            if(map[(y+b)*w+x+a]>=13)
                distance=std::min(distance,std::max(std::abs(a),std::abs(b)));
        maxMiss=std::max(maxMiss,distance);
        CHECK(distance<=5);
    }
}

void inspect(const Map &map) {
    static Map bulk;
    static std::array<int,pixels> queue;
    int area=0,peak=0,components=0;
    bulk=map;
    ++inspected;
    for(int i=0;i<pixels;++i) {
        if(!map[i]) continue;
        int x=i%w,y=i/w;
        margin=std::min({margin,x,w-1-x,y,h-1-y});
        maxY=std::max(maxY,y);
        peak=std::max(peak,int(map[i]));
        area+=map[i]>=13;
    }
    CHECK(margin>=5 && maxY<253);
    CHECK(area>5000 && area<46000 && peak>=110);
    minArea=std::min(minArea,area);
    // At 5% height the thin tail, both ear tips and every foot still have
    // an unbroken path through the paper. Ignore only subpixel specks.
    for(int i=0;i<pixels;++i) if(bulk[i]>=13) {
        int end=1;
        queue[0]=i;
        bulk[i]=0;
        for(int j=0;j<end;++j) for(int offset:{-w,-1,1,w}) {
            int k=queue[j]+offset;
            if(bulk[k]>=13) {
                queue[end++]=k;
                bulk[k]=0;
            }
        }
        components+=end>=4;
    }
    CHECK(components==1);
}

double delta(const Map &a,const Map &b) {
    int sum=0,diff=0;
    for(int i=0;i<pixels;++i) {
        diff+=std::abs(int(a[i])-b[i]);
        sum+=a[i];
    }
    return double(diff)/std::max(1,sum);
}

void sample(const SCModel &m,SCPaperMesh *paper,int samples) {
    static Map still,again,before,after;
    const auto points=shell(m.mesh);
    auto f=motion(.58,-1.,.19);
    draw(paper,f,still);
    draw(paper,motion(.58+tau,-1.,.19),again);
    CHECK(delta(still,again)<.001);
    draw(paper,motion(.58+tau*.37,-1.,.19),again);
    CHECK(delta(still,again)>.025);

    for(int j=0;j<samples;++j) {
        const double u=double(j)/(samples-1);
        const double heading=std::cos(tau*.5*std::clamp((u-.32)/.36,0.,1.));
        auto step=motion(3.53*tau*u-.43,heading,1.66*u);
        if(u<.15) {step.move=SCRoamDive;step.elapsed=2.55*(.58+.42*u/.15);}
        if(u>.85) {step.move=SCRoamEmerge;step.elapsed=2.15*.35*(u-.85)/.15;}
        draw(paper,step,again);
        inspect(again);
        if(j%(samples/8)==0 || j==samples-1) compare(again,points,m,step);
    }
    draw(paper,motion(.67,-.0001,.3),before);
    draw(paper,motion(.67,+.0001,.3),after);
    turnChange=std::max(turnChange,delta(before,after));
    CHECK(turnChange<.004);
    CHECK(before==after);
    // Neither display scaling nor the history of preceding poses changes
    // the normalized imprint.
    f.size=288.;
    draw(paper,f,again);
    CHECK(still==again);
    Paper implicit(sc_paper_mesh_make(&m,nullptr),sc_paper_mesh_free);
    CHECK(implicit);
    draw(implicit.get(),f,before);
    CHECK(before==again);
}

// An optional portable preview with a fixed upper-left light. The height
// data come from the production mesh path. No system UI or GPU is used.
void sheet(std::FILE *file,SCPaperMesh *paper) {
    static std::array<Map,4> maps;
    constexpr double heading[4]={1.,.86,0.,-1.};
    for(int i=0;i<4;++i) draw(paper,motion(.23+1.73*i,heading[i],.3*i),maps[i]);
    for(int y=0;y<h;++y) for(auto &map:maps) for(int x=0;x<w;++x) {
        auto height=[&](int dx,int dy) {
            return map[w*std::clamp(y+dy,0,h-1)+std::clamp(x+dx,0,w-1)]/255.;
        };
        const double a=(height(1,0)-height(-1,0))*6.8;
        const double b=(height(0,1)-height(0,-1))*6.8;
        const double z=height(0,0),magnitude=std::sqrt(1+a*a+b*b);
        const double diffuse=(.48*a+.733*b+.575)/magnitude-.575;
        const double silk=std::pow(std::clamp((.292*a+.437*b+.85)/magnitude,0.,1.),12.);
        const double ring=.25*(height(4,0)+height(-4,0)+height(0,4)+height(0,-4));
        const double shine=.86*std::max(0.,diffuse)+.109*std::max(0.,silk-.143)+.072*z;
        const double shade=.421*std::max(0.,-diffuse)+.293*std::max(0.,height(-5,-8)-z)+.61*std::max(0.,ring-z);
        for(double base:{.30,.526,.532}) {
            const double value=(base*(1-shade)+.071*shade)*(1-shine)+.99*shine;
            std::fputc(int(255*std::clamp(value,0.,1.)+.5),file);
        }
    }
}
} // namespace

int main(int argc,char **argv) {
    int first=1,samples=40;
    std::FILE *gallery=nullptr;
    if(argc>1 && !std::strcmp(argv[first],"--dense")) {samples=128;++first;}
    if(argc>first+2 && !std::strcmp(argv[first],"--sheet")) {
        gallery=std::fopen(argv[first+1],"wb");
        CHECK(gallery);
        first+=2;
        std::fprintf(gallery,"P6\n%d %d\n255\n",w*4,(argc-first)*h);
    }
    if(first>=argc) {
        std::fprintf(stderr,"Usage: paper-mesh [--dense] [--sheet contact.ppm] file.cat ...\n");
        return 2;
    }
    sc_paper_mesh_free(nullptr);
    CHECK(!sc_paper_mesh_make(nullptr,nullptr));
    for(int i=first;i<argc;++i) {
        modelName=argv[i];
        auto m=SCModel::open(modelName);
        CHECK(m);
        Paper paper(sc_paper_mesh_make(m.get(),m.get()),sc_paper_mesh_free);
        CHECK(paper);
        if(i==first) guards(*m,paper.get());
        sample(*m,paper.get(),samples);
        if(gallery) sheet(gallery,paper.get());
    }
    if(gallery) CHECK(std::fclose(gallery)==0);
    std::printf("PASS PaperMesh %d models, %d checks, %d draws (%.1f us/draw), %d profiles, "
                "%llu full-resolution skin samples, furthest %d px from relief, "
                "smallest %d px, margin %d px, bottom %.3f, turn delta %.5f\n",
                argc-first,checks,frames,totalUs/frames,inspected,(unsigned long long)projected,maxMiss,
                minArea,margin,(maxY+.5-192)/160.,turnChange);
}
