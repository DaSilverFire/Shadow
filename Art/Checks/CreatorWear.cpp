// Link with the shared engine and run against Assets/Cats/*.cat. No GPU required.
// core=Sources/ShadowCore
// clang++ -std=c++17 -O2 -I "$core/include" -I "$core" "$core"/*.cpp Art/Checks/CreatorWear.cpp -o /tmp/wear
// /tmp/wear Assets/Cats/*.cat
#include "Model.hpp"
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>

namespace {
using shadow::V3;
using shadow::length;
using Vertices=std::vector<SCVertex>;
using Parts=std::vector<SCWearPart>;
using Owner=std::unique_ptr<SCWearKit,decltype(&sc_wear_free)>;
const Parts eclipse={{SCWearCollar,SCWearBase,0x243d69,0,0,0,100,0},
                     {SCWearCollar,SCWearStar,0xf8bc39,0,0,0,100,0}};
const Parts outfit={{SCWearHat,SCWearBase,0xb54b58,0,0,0,100,0},
                    {SCWearHat,SCWearHeart,0xf46978,0,0,0,100,0},
                    {SCWearGlasses,SCWearBase,0x3d4569,0,0,0,100,0},
                    {SCWearGlasses,SCWearBead,0xfff1d1,88,15,0,65,0},
                    eclipse[0],eclipse[1],
                    {SCWearBackpack,SCWearBase,0x358578,0,0,0,100,0},
                    {SCWearBackpack,SCWearDisc,0x75caba,0,0,0,100,0}};
int models=0, coats=0, meshes=0, gestures=0, errors=0;
long long triangles=0;
double smallest=1, closest=10;
std::string context;
void require(bool ok,const char *message) {
    if (!ok) throw std::runtime_error(context+" "+message);
}

struct Mesh : SCMemeMesh {
    Owner owner;
    Mesh(const SCModel &pet,const Vertices &v,const Parts &parts)
        : SCMemeMesh{}, owner(sc_wear_make(&pet,parts.data(),int(parts.size()),v.data(),int(v.size()),this),
                              sc_wear_free) {
        require(owner && vertices && indices,"accessory did not fit");
        require(vertexCount>0 && vertexCount<65536 && indexCount>0 && indexCount%3==0,
                "invalid mesh counts");
        require(!fit.kind,"custom piece activated a Set reaction");
        ++meshes;
    }
};
V3 read(const float *p) { return {p[0],p[1],p[2]}; }
int rgb(const SCVertex &v) { return int(v.uv[0])*256+int(v.uv[1]); }

void geometry(const Mesh &mesh,bool topology=false) {
    std::map<std::pair<uint32_t,uint32_t>,int> edges;
    for (int i=0;i<mesh.vertexCount;++i) {
        const auto &v=mesh.vertices[i];
        auto p=read(v.position);
        require(std::abs(p.x)<2 && std::abs(p.y)<3 && std::abs(p.z)<3.7,"outside bind space");
        require(std::abs(length(read(v.normal))-1)<1e-5,"bad normal");
        require(v.uv[0]>=0 && v.uv[0]<=65535 && v.uv[1]>=0 && v.uv[1]<=255,"invalid pigment");
        int total=0;
        for (int k=0;k<4;++k) {
            require(v.bones[k]<48,"extra joint");
            total+=v.weights[k];
        }
        require(total==255 && v.weights[0]>0,"bad weights");
    }
    for (int i=0;i<mesh.indexCount;i+=3) {
        const auto *ix=mesh.indices+i;
        for (int j=0;j<3;++j) {
            require(ix[j]<uint32_t(mesh.vertexCount),"invalid index");
            if (topology) ++edges[{ix[j],ix[(j+1)%3]}];
        }
        const auto &a=mesh.vertices[ix[0]], &b=mesh.vertices[ix[1]], &c=mesh.vertices[ix[2]];
        auto n=cross(read(b.position)-read(a.position),read(c.position)-read(a.position));
        require(length(n)>1e-10,"zero-area face");
        require(dot(n,read(a.normal)+read(b.normal)+read(c.normal))>0,"inverted face");
        smallest=std::min(smallest,length(n));
        ++triangles;
    }
    if (topology) for (auto &edge:edges)
        require(edge.second==1 && edges.at({edge.first.second,edge.first.first})==1,"open seam");
}

void movement(const SCModel &pet,const Mesh &mesh,SCCreatorFace face,int head) {
    // Skinned silhouette, including the Mac/Windows stroke. The radial bound
    // covers every camera yaw, including the rear seam on a turning model.
    for (int clip:{SCIdle,SCWalk,SCRun,SCSit,SCLeft,SCRight,SCBoth,SCMeow,SCSleep,SCWake})
        for (int step=0;step<6;++step) {
            SCPortrait p{};
            sc_model_portrait(&pet,clip,(step+.25)/6.,0,108,&p);
            sc_creator_face_pose(&pet,face,&p);
            sc_shape_head(&pet,head,head,&p);
            double c=std::cos(p.elevation),s=std::sin(p.elevation);
            require(p.boneCount==48,"unexpected motion rig");
            for (int i=0;i<mesh.vertexCount;++i) {
                auto &v=mesh.vertices[i];
                auto xyz=read(v.position);
                V3 q{};
                for (int j=0;j<4;++j) if (v.weights[j]) {
                    auto *b=p.skin[v.bones[j]];
                    auto row=[&](int k) { return dot(xyz,read(b+k))+b[k+3]; };
                    q=q+V3{row(0),row(4),row(8)}*(v.weights[j]/255.);
                }
                auto r=std::sqrt(q.x*q.x+q.y*q.y);
                auto margin=std::min({4.76*.64-r,4.76*.88-q.z*c-r*s,4.76*.42+q.z*c-r*s})-.053;
                require(std::isfinite(q.x+q.y+q.z) && margin>0,"desktop canvas clipped");
                closest=std::min(closest,margin);
            }
            ++gestures;
        }
}

void fitted(const SCModel &pet,const Vertices &source) {
    ++coats;
    for (int b:{0,-100,100}) {
        context=std::string(pet.name)+" / size "+std::to_string(b);
        auto v=source;
        SCCreatorFace face{b,b,b,b,b,b,b,b,b};
        if (b) {
            require(sc_shape_body(&pet,{b,b,b,b,b,b,b},v.data(),int(v.size())),"body");
            require(sc_groom(&pet,{b>0?1:3,2,1,-1,100},v.data(),int(v.size())),"groom");
            require(sc_creator_face(&pet,face,v.data(),int(v.size())),"face");
        }
        const auto before=v;
        Mesh gear(pet,v,outfit);
        require(gear.fit.crown>1.6 && gear.fit.back>.88 && gear.fit.width>.39,"bad fit metadata");
        geometry(gear);
        movement(pet,gear,face,b);
        require(!std::memcmp(v.data(),before.data(),v.size()*sizeof(SCVertex)),"source mesh changed");
        Mesh collar(pet,v,eclipse);
        int navy=0,gold=0;
        for (int i=0;i<collar.vertexCount;++i) {
            const auto &x=collar.vertices[i];
            if (rgb(x)==eclipse[0].color) ++navy;
            if (rgb(x)==eclipse[1].color) {
                require(x.bones[0]==pet.rig.chest,"pendant left chest");
                ++gold;
            }
        }
        require(navy>24 && gold>24,"missing Eclipse colors");
    }
}

// Exercise one editable property at a time with an unchanged base and a
// single asymmetric badge. Measurements are relative to the local viewer.
void transforms(const SCModel &pet,const Vertices &v,int slot) {
    context=std::string(pet.name)+" / transform "+std::to_string(slot);
    Parts parts={{slot,SCWearBase,0x244364,0,0,0,100,0}};
    Mesh body(pet,v,parts);
    parts.push_back({slot,SCWearHeart,0xf18a51,0,0,0,100,0});
    Mesh reference(pet,v,parts);
    auto first=body.vertexCount;
    auto count=reference.vertexCount-first;
    require(count>0,"missing badge");
    auto center=[&](const Mesh &m) {
        require(m.vertexCount==reference.vertexCount &&
                !std::memcmp(m.vertices,body.vertices,first*sizeof(SCVertex)),"decoration moved its base");
        V3 sum{};
        for (int i=first;i<m.vertexCount;++i) sum=sum+read(m.vertices[i].position);
        return sum*(1./count);
    };
    const auto rest=center(reference);
    for (auto field:{&SCWearPart::x,&SCWearPart::y,&SCWearPart::depth,
                    &SCWearPart::size,&SCWearPart::tilt,&SCWearPart::color}) {
        auto updated=parts;
        updated[1].*field=field==&SCWearPart::size ? 150 : field==&SCWearPart::color ? 0x386ac9 : 45;
        Mesh edited(pet,v,updated);
        auto mid=center(edited);
        const double direction=slot==SCWearBackpack ? -1. : 1.;
        if (field==&SCWearPart::x) require(direction*(mid.x-rest.x)>.05,"across");
        if (field==&SCWearPart::y) require(mid.z>rest.z+.035,"height");
        if (field==&SCWearPart::depth) require(direction*(rest.y-mid.y)>.02,"depth");
        double change=0;
        int pigments=0;
        for (int i=first;i<edited.vertexCount;++i) {
            auto a=read(reference.vertices[i].position)-rest;
            auto b=read(edited.vertices[i].position)-mid;
            change=std::max(change,length(a-b));
            pigments+=rgb(edited.vertices[i])!=rgb(reference.vertices[i]);
            if (field==&SCWearPart::size) require(length(a*1.5-b)<.00001,"uniform scale");
        }
        if (field==&SCWearPart::tilt) require(change>.02,"rotation");
        if (field==&SCWearPart::color) require(change==0 && pigments>40,"color edit");
        else require(!pigments,"transform changed color");
    }
    // The last bead should sit clear of a larger knot and still respond
    // to depth edits. Check the order actually changes the top surface.
    if (slot==SCWearHat) {
        Parts stacked={parts[0],{slot,SCWearBow,0xee3549,0,0,0,145,0}};
        Mesh knot(pet,v,stacked);
        stacked.push_back({slot,SCWearBead,0xfff4d2,0,0,0,55,0});
        Mesh assembly(pet,v,stacked);
        double bow=0,pearl=0;
        for (int i=first;i<assembly.vertexCount;++i) {
            auto &projection=i<knot.vertexCount ? bow : pearl;
            auto p=read(assembly.vertices[i].position);
            projection=std::max(projection,-p.y*std::cos(.095)-p.z*std::sin(.095));
        }
        require(pearl>bow+.003,"bead obscured by bow");
    }
}

void controls(const SCModel &pet,const Vertices &v) {
    for (int slot=SCWearHat;slot<=SCWearBackpack;++slot) {
        transforms(pet,v,slot);
        for (int detail=SCWearBase;detail<=SCWearBand;++detail) {
            context=std::string(pet.name)+" / mount "+std::to_string(slot)+" / shape "+std::to_string(detail);
            Parts parts={{slot,detail,0x97b3c4,0,0,0,100,0}};
            Mesh a(pet,v,parts);
            geometry(a,true);
            for (int sign:{-1,1}) {
                auto test=parts;
                auto &q=test[0];
                q.x=q.y=q.depth=100*sign;
                q.size=sign<0 ? 50 : 160;
                q.tilt=180*sign;
                q.color=sign>0 ? 0xffffff : 0;
                Mesh b(pet,v,test);
                geometry(b);
                require(a.vertexCount==b.vertexCount &&
                        std::memcmp(a.vertices,b.vertices,a.vertexCount*sizeof(SCVertex)),
                        "transform had no effect");
            }
        }
    }
    context=std::string(pet.name)+" / layering";
    Parts layers={eclipse[0],eclipse[1],eclipse[1]};
    layers[2].color=0x63abde;
    Mesh a(pet,v,layers);
    std::swap(layers[1],layers[2]);
    Mesh b(pet,v,layers);
    require(a.vertexCount==b.vertexCount && a.indexCount==b.indexCount,"layer reorder changed topology");
    bool reordered=false;
    for (int i=0;i<a.vertexCount;++i) {
        auto &first=a.vertices[i], &second=b.vertices[i];
        require(!std::memcmp(first.position,second.position,sizeof(first.position)),"layer shifted");
        reordered|=rgb(first)!=rgb(second);
    }
    require(reordered,"layer color order lost");
    Parts max(SCWearLimit,{SCWearHat,SCWearHeart,0x123456,0,0,0,100,0});
    Mesh all(pet,v,max);
    geometry(all);
}

void malformed(const SCModel &pet,const Vertices &v) {
    auto fail=[&](const SCModel *m,const SCWearPart *parts,int n,const SCVertex *f,int count) {
        SCMemeMesh result{};
        result.vertices=v.data();
        result.indices=pet.mesh.indices;
        result.vertexCount=result.indexCount=1;
        Owner own(sc_wear_make(m,parts,n,f,count,&result),sc_wear_free);
        require(!own && !result.vertices && !result.indices && !result.vertexCount && !result.indexCount,
                "malformed input retained a mesh");
        ++errors;
    };
    auto part=eclipse.front();
    context=std::string(pet.name)+" / validation";
    int n=int(v.size());
    require(!sc_wear_make(&pet,&part,1,v.data(),n,nullptr),"accepted null output");
    sc_wear_free(nullptr);
    fail(nullptr,&part,1,v.data(),n);
    fail(&pet,nullptr,1,v.data(),n);
    fail(&pet,&part,1,nullptr,n);
    fail(&pet,&part,1,v.data(),n-1);
    for (int count:{-1,0,SCWearLimit+1}) fail(&pet,&part,count,v.data(),n);
    SCWearPart repeated[]={part,part};
    fail(&pet,repeated,2,v.data(),n);
    auto invalid=[&](int32_t SCWearPart::*member,int a,int b) {
        for (int t:{a,b}) {
            auto q=part;
            q.*member=t;
            fail(&pet,&q,1,v.data(),n);
        }
    };
    invalid(&SCWearPart::mount,0,5);
    invalid(&SCWearPart::shape,-1,8);
    invalid(&SCWearPart::color,-1,0x1000000);
    for (auto member:{&SCWearPart::x,&SCWearPart::y,&SCWearPart::depth}) invalid(member,-101,101);
    invalid(&SCWearPart::size,49,161);
    invalid(&SCWearPart::tilt,-181,181);
    auto damaged=v;
    damaged[0].position[0]=std::numeric_limits<float>::quiet_NaN();
    fail(&pet,&part,1,damaged.data(),n);
    damaged[0]=v[0];
    damaged[0].weights[0]=0;
    fail(&pet,&part,1,damaged.data(),n);
    damaged[0]=v[0];
    damaged[0].bones[0]=48;
    fail(&pet,&part,1,damaged.data(),n);
}
} // namespace

int main(int argc,char **argv) {
    if (argc<2) return 2;
    try {
        for (int i=1;i<argc;++i) {
            auto pet=SCModel::open(argv[i]);
            require(bool(pet),argv[i]);
            const auto &mesh=pet->mesh;
            Vertices v(mesh.vertices,mesh.vertices+mesh.vertexCount);
            if (i==1 || !std::strcmp(pet->name,"Shadow")) {
                controls(*pet,v);
                malformed(*pet,v);
            }
            fitted(*pet,v);
            for (int j=1;j<=sc_look_count();++j)
                if (!std::strcmp(mesh.name,sc_look_info(j).base)) {
                    require(sc_model_look(pet.get(),j,-1,v.data(),int(v.size())),"coat variant");
                    fitted(*pet,v);
                }
            ++models;
        }
    } catch(const std::exception &e) {
        std::fprintf(stderr,"FAIL %s\n",e.what());
        return 1;
    }
    std::printf("Creator wear PASS: %d models, %d coats, %d meshes, %d poses, %d invalid inputs rejected.\n",
                models,coats,meshes,gestures,errors);
    std::printf("%lld triangles, min double area %.9f, min canvas clearance %.4f model units.\n",
                triangles,smallest,closest);
}
