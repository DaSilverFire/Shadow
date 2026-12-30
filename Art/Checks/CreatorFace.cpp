// Link with ShadowCore and run with Assets/Cats/*.cat, or pass a short list
// of body files while adjusting a single family. No UI or renderer required.
#include "Model.hpp"
#include "StudioDetail.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace {
using shadow::V3;
using shadow::cross;
using shadow::dot;
using shadow::length;
using Vertices=std::vector<SCVertex>;

const char *name="";
int setting=-1, designs=0, poses=0, hinges=0;
double minEye=10, minNose=10, minJoin=10;
void require(bool condition,const char *message) {
    if (condition) return;
    std::fprintf(stderr,"CreatorFace: %s, setting %d: %s\n",name,setting,message);
    std::exit(1);
}
V3 read(const float *p) { return {p[0],p[1],p[2]}; }
V3 project(const SCPortrait &p,int joint,V3 v) {
    const auto *m=p.skin[joint];
    return {dot(v,read(m))+m[3],dot(v,read(m+4))+m[7],dot(v,read(m+8))+m[11]};
}
bool finite(SCPoint p) { return std::isfinite(p.x) && std::isfinite(p.y); }

// Cast toward the back of the skull at the actual fitted point. This finds
// gaps between the separate button and the bridge that front views can hide.
double surface(const SCMesh &m,const Vertices &vertices,V3 p) {
    const auto part=m.parts[2];
    double first=10;
    for (uint32_t i=0;i<part.count;i+=3) {
        const auto *tri=m.indices+part.first+i;
        const auto a=read(vertices[tri[0]].position),b=read(vertices[tri[1]].position),
                   c=read(vertices[tri[2]].position);
        if (p.x<std::min({a.x,b.x,c.x}) || p.x>std::max({a.x,b.x,c.x}) ||
            p.z<std::min({a.z,b.z,c.z}) || p.z>std::max({a.z,b.z,c.z})) continue;
        const auto e=b-a, f=c-a;
        const double area=cross(e,f).y;
        if (std::abs(area)<1.e-11) continue;
        const double u=cross(p-a,f).y/area,v=cross(e,p-a).y/area;
        if (u>=-1.e-6 && v>=-1.e-6 && u+v<=1.000001)
            first=std::min(first,a.y+u*e.y+v*f.y);
    }
    require(first<0,"ray did not hit the front of the fitted head");
    return first;
}

// The side-facing lenses sit obliquely against the skull. Test the actual
// inlay, including its embedded rim, in a horizontal socket frame. Small
// buckets by height keep the full vertex sweep linear in practice.
struct Skull {
    const SCMesh &mesh;
    const Vertices &vertices;
    std::array<std::vector<uint32_t>,192> bands;
    static int band(double z) { return std::clamp(int((z-1.)*192),0,191); }
    Skull(const SCMesh &m,const Vertices &v):mesh(m),vertices(v) {
        const auto &head=m.parts[2];
        for (uint32_t i=0;i<head.count;i+=3) {
            auto tri=m.indices+head.first+i;
            const int a=band(v[tri[0]].position[2]),b=band(v[tri[1]].position[2]),c=band(v[tri[2]].position[2]);
            for (int k=std::min({a,b,c});k<=std::max({a,b,c});++k) bands[k].push_back(head.first+i);
        }
    }
    // Return the signed gap to the nearest local sheet facing the ray.
    // A whisker crossing in front of a socket is not the socket itself.
    double gap(V3 p,V3 outward) const {
        double best=10;
        for (auto i:bands[band(p.z)]) {
            const auto tri=mesh.indices+i;
            const auto a=read(vertices[tri[0]].position);
            const auto e=read(vertices[tri[1]].position)-a;
            const auto f=read(vertices[tri[2]].position)-a;
            const auto n=cross(e,f);
            const double area=dot(n,outward);
            if (area<1.e-11) continue;
            const auto q=p-a;
            const double u=dot(cross(q,f),outward)/area, v=dot(cross(e,q),outward)/area;
            if (u< -1.e-6 || v< -1.e-6 || u+v>1.000001) continue;
            const double d=dot(q,n)/area;
            if (std::abs(d)<std::abs(best)) best=d;
        }
        return best;
    }
    template<class F> void each(int part,F visit) const {
        const auto &p=mesh.parts[part];
        std::vector<bool> seen(vertices.size());
        for (uint32_t i=0;i<p.count;++i) {
            const auto j=mesh.indices[p.first+i];
            if (!seen[j]) visit(vertices[j]);
            seen[j]=true;
        }
    }
};

int profile(const char *id) {
    if (!std::strcmp(id,"Kiwi")) return SCMouthGecko;
    if (!std::strcmp(id,"Shelly")) return SCMouthTurtle;
    if (!std::strcmp(id,"Lotus")) return SCMouthAxolotl;
    if (!std::strcmp(id,"Oat") || !std::strcmp(id,"Clove")) return SCMouthCapybara;
    if (!std::strcmp(id,"Nimbus") || !std::strcmp(id,"Lilac") ||
        !std::strcmp(id,"Burr") || !std::strcmp(id,"Posy")) return SCMouthStandard;
    return -1;
}
void attachment(const SCMesh &mesh,const Vertices &v,const SCFaceFit &fit,int shape) {
    const Skull skull(mesh,v);
    for (int side:{0,1}) {
        // In these nine assets the iris fans are parts 6 and 8. Each is
        // followed immediately by a thin rim that cuts into the skin.
        const int part=side ? 8 : 6;
        require(part+1<mesh.partCount && mesh.parts[part].count && mesh.parts[part+1].count,
                "missing iris or rim");
        const auto &center=v[mesh.indices[mesh.parts[part].first]];
        const auto socket=read(center.position);
        require(std::abs(socket.x-(side?-fit.eyeX:fit.eyeX))<.0001 && std::abs(socket.z-fit.eyeZ)<.0001,
                "eye center does not match fitted socket");
        auto n=read(center.normal);
        n.z=0;
        require(length(n)>.5 && n.y<0,"invalid socket direction");
        n=n*(1./length(n));
        int pupil=0;
        skull.each(part,[&](const SCVertex &pt){
            const double d=skull.gap(read(pt.position),n);
            require(std::abs(d)<.105,"iris has no nearby socket");
            if (std::hypot(pt.uv[0]-.5,pt.uv[1]-.5)<.25) {
                ++pupil;
                require(d>.008,"inner iris hidden");
            }
        });
        require(pupil>0,"missing pupil");
        double inside=10,outside=-10;
        skull.each(part+1,[&](const SCVertex &pt){
            const double d=skull.gap(read(pt.position),n);
            if (shape==SCMouthGecko) require(std::abs(d)<.105,"gecko rim detached");
            if (d==10) return; // A tangent can miss. Do not count a miss as exposed.
            inside=std::min(inside,d);
            outside=std::max(outside,d);
        });
        require(inside<-.003 && outside>.003,"rim misses socket");
    }

    // The pond animals and capybaras use painted nostrils and an internal
    // bridge. The chinchilla and hedgehog instead have an exposed button.
    // Compare every nose point at its own x,z, not at the height of the tip.
    double root=10,front=-10;
    skull.each(3,[&](const SCVertex &pt){
        const double d=skull.gap(read(pt.position),{0,-1,0});
        root=std::min(root,d);
        front=std::max(front,d);
    });
    if (shape==SCMouthStandard) {
        require(root<-.004 && front>.01 && front<1.,"button detached or buried");
        minNose=std::min(minNose,front);
        minJoin=std::min(minJoin,-root);
    } else require(front<-.01 && root>-.6,"internal nose bridge exposed or missing");
}

void checkSkin(const SCModel &m,const Vertices &before,const Vertices &after) {
    for (size_t i=0;i<before.size();++i) {
        const auto &a=before[i],&b=after[i];
        if (a.bones[0]<5 || a.bones[0]>16) {
            require(!std::memcmp(&a,&b,sizeof a),"paw or non-face vertex moved");
            continue;
        }
        require(!std::memcmp(a.bones,b.bones,sizeof a.bones) && !std::memcmp(a.weights,b.weights,sizeof a.weights)
                && !std::memcmp(a.uv,b.uv,sizeof a.uv),"weights or surface address changed");
        const auto n=read(b.normal);
        require(std::isfinite(dot(n,n)) && length(read(a.position)-read(b.position))<.4,
                "invalid normal or excessive travel");
    }
    for (int i=2;i<m.mesh.partCount;++i) {
        const auto &part=m.mesh.parts[i];
        for (uint32_t t=0;t<part.count;t+=3) {
            const auto *tri=m.mesh.indices+part.first+t;
            const auto normal=[&](const Vertices &v){
                const auto p=read(v[tri[0]].position);
                return cross(read(v[tri[1]].position)-p,read(v[tri[2]].position)-p);
            };
            const auto n=normal(before);
            const double area=dot(n,n);
            if (area>=1.e-16) require(dot(normal(after),n)>.03*area,"inverted a face triangle");
        }
    }
}

// Kiwi and Shelly have no external ears. Their upper temple handles must
// remain independently useful, including when the only edit is crown tilt.
void checkCrown(const SCModel &m,const Vertices &base) {
    SCPortrait pose{};
    sc_model_portrait(&m,SCIdle,.03,0,239,&pose);
    auto handles=[&](int spread,int tilt) {
        auto v=base;
        SCCreatorFace s{};
        s.earSpread=spread;
        s.earTilt=tilt;
        require(sc_creator_face(&m,s,v.data(),int(v.size())),"crown fit failed");
        checkSkin(m,base,v);
        SCFacePoints h{};
        require(sc_creator_face_points(&m,v.data(),int(v.size()),&pose,&h),"missing crown handle");
        return h;
    };
    const auto idle=handles(0,0),wide=handles(100,0),narrow=handles(-100,0);
    const auto up=handles(0,100),down=handles(0,-100);
    for (int i=0;i<2;++i) {
        const auto center=idle.ears[i];
        const double sign=i ? -1.:1.;
        const double dx=sign*(wide.ears[i].x-narrow.ears[i].x),dy=down.ears[i].y-up.ears[i].y;
        require(finite(center) && sign*center.x>0,"crown handles crossed");
        require(dx>6. && dy>3.,"crown controls too small to use");
        require(sign*(wide.ears[i].x-center.x)>1. && sign*(center.x-narrow.ears[i].x)>1.,
                "crown spread must move both handles outward");
        require(center.y-up.ears[i].y>1. && down.ears[i].y-center.y>1.,
                "crown tilt must move both handles vertically");
        for (const auto &h:{wide,narrow,up,down}) {
            require(std::hypot(h.eyes[i].x-idle.eyes[i].x,h.eyes[i].y-idle.eyes[i].y)<.001,
                    "crown adjustment displaced the iris");
        }
        std::printf("%s crown %d, 239 px tile: spread %.3f, tilt %.3f px.\n",m.name,i,dx,dy);
    }
}

void exercise(const SCModel &m,SCCreatorFace style,const Vertices &before) {
    auto fitted=before;
    const int n=m.mesh.vertexCount;
    require(sc_creator_face(&m,style,fitted.data(),n)==1,"fit failed");
    checkSkin(m,before,fitted);
    const auto fit=sc_creator_face_fit(&m,style);
    const auto &mesh=m.mesh;
    int eye=-1;
    for (int j=3;j<mesh.partCount;++j) {
        const auto &part=mesh.parts[j];
        if (part.count && mesh.paints[part.paint].kind==SCPaintByMap) {
            eye=int(mesh.indices[part.first]);
            break;
        }
    }
    require(eye>=0,"missing iris");
    const auto center=read(fitted[eye].position);
    require(std::abs(fit.eyeX-center.x)<.0001 && std::abs(fit.eyeZ-center.z)<.0001,
            "shader socket does not match iris");
    const double gap=surface(mesh,fitted,center)-center.y;
    minEye=std::min(minEye,gap);
    require(gap>.010 && gap<.105,"eye detached or hidden");

    SCMuzzleMesh jaw{};
    if (m.dog) {
        const int shape=profile(m.name);
        if (shape>=0) {
            attachment(mesh,fitted,fit,shape);
            if (shape==SCMouthGecko) {
                // Detail fur is the last skin edit. It must not grow back
                // through the iris after a successful socket adjustment.
                SCStudioDetail detail{};
                detail.fur=100;
                auto brushed=fitted;
                require(sc_detail_fit(&m,detail,brushed.data(),n),"fur fit failed");
                attachment(mesh,brushed,fit,shape);
            }
        } else {
            const auto &nose=mesh.parts[3];
            V3 tip{0,10,0};
            double rear=-10;
            for (uint32_t i=0;i<nose.count;++i) {
                const auto p=read(fitted[mesh.indices[nose.first+i]].position);
                if (p.y<tip.y) tip=p;
                rear=std::max(rear,p.y);
            }
            const double y=surface(mesh,fitted,{0,0,tip.z});
            minNose=std::min(minNose,y-tip.y);
            minJoin=std::min(minJoin,rear-y);
            require(y>tip.y+.01 && rear>y+.004,"button detached or buried");
        }
        SCMuzzle *owner=sc_muzzle_make(&m,fitted.data(),n,&jaw);
        require(owner && jaw.headCount>0 && jaw.mouthCount>0,"cannot fit hinged mouth");
        if (shape>=0) require(jaw.fit.profile==shape,"wrong mouth profile");
        for (int i=0;i<jaw.headCount+jaw.mouthCount;++i)
            require(jaw.indices[i]<uint32_t(jaw.vertexCount),"invalid hinge index");
        sc_muzzle_free(owner);
        ++hinges;
    }
    for (int clip:{SCIdle,SCMeow,SCYawn,SCSleep}) {
        for (double yaw:{-1.35,-.47,0.,.47,1.35}) {
            SCPortrait p{};
            sc_model_portrait(&m,clip,clip==SCIdle?.03:.42,yaw,138,&p);
            require(p.boneCount==48,"wrong skeleton");
            if (m.dog) sc_muzzle_pose(jaw.fit,&p);
            const auto original=p;
            sc_creator_face_pose(&m,style,&p);
            require(p.boneCount==original.boneCount && p.anchor.x==original.anchor.x &&
                    p.anchor.y==original.anchor.y && p.span==original.span,"pose anchor changed");
            for (int j=0;j<p.boneCount;++j) {
                for (float f:p.skin[j]) require(std::isfinite(f),"non-finite skin matrix");
                if (j<8 || j==12 || j>16)
                    require(!std::memcmp(p.skin[j],original.skin[j],sizeof p.skin[j]),"unrelated bone moved");
            }
            // In a blink, only the eye and gaze matrices shrink. Their moved
            // pivot must travel with the head rather than returning to rest.
            const auto ref=read(mesh.vertices[eye].position);
            for (int j:{m.rig.eye[0],m.rig.gaze[0]}) {
                const V3 base=m.rig.rest[j].at;
                const V3 delta{center.x-ref.x+(fit.eyeScale-1.)*(base.x-ref.x),0,
                               center.z-ref.z+(fit.eyeScale-1.)*(base.z-ref.z)};
                const V3 actual=project(p,j,base+delta)-project(original,j,base);
                const V3 expected=project(p,m.rig.head,base+delta)-project(p,m.rig.head,base);
                require(length(actual-expected)<2.e-5,"eye pivot drift during blink");
            }
            sc_shape_head(&m,30,-35,&p);
            SCFacePoints points{};
            require(sc_creator_face_points(&m,fitted.data(),n,&p,&points) && finite(points.nose),
                    "could not project face handles");
            for (int i=0;i<2;++i)
                require(finite(points.eyes[i]) && finite(points.ears[i]) && finite(points.cheeks[i]) &&
                        finite(points.muzzle[i]),"non-finite handle");
            // The handle tracks the visible centre of the whole fitted iris,
            // including the actual guide's gaze and the older head controls.
            V3 gaze{};
            for (int k=0;k<4;++k) {
                const auto &v=fitted[eye];
                gaze=gaze+project(p,v.bones[k],center)*(v.weights[k]/255.);
            }
            const double x=p.span*(gaze.x*std::cos(yaw)-gaze.y*std::sin(yaw));
            const double y=-p.span*((gaze.x*std::sin(yaw)+gaze.y*std::cos(yaw))*std::sin(p.elevation)
                                    +gaze.z*std::cos(p.elevation));
            require(std::hypot(x-points.eyes[0].x,y-points.eyes[0].y)<.001,"eye handle registration");
            if (yaw==0 && clip==SCIdle)
                require(points.eyes[0].x>points.eyes[1].x && points.ears[0].x>points.ears[1].x &&
                        points.muzzle[0].x>points.muzzle[1].x && points.cheeks[0].x>points.cheeks[1].x,
                        "swapped left/right controls");
            ++poses;
        }
    }
    ++designs;
}

void check(const char *file) {
    name=file;
    setting=-1;
    auto actor=SCModel::open(file);
    require(bool(actor),"open");
    const auto &m=*actor;
    const int n=m.mesh.vertexCount;
    Vertices base(m.mesh.vertices,m.mesh.vertices+n);
    require(!sc_creator_face(&m,{},nullptr,n) && !sc_creator_face(&m,{},base.data(),n-1)
            && !sc_creator_face(nullptr,{},base.data(),n),"invalid arguments accepted");
    SCCreatorFace bad{};
    bad.nose=101;
    require(!sc_creator_face(&m,bad,base.data(),n),"unbounded slider accepted");
    require(sc_creator_face(&m,{},base.data(),n) && !std::memcmp(m.mesh.vertices,base.data(),n*sizeof(SCVertex)),
            "neutral face changed the template");
    Vertices groomed=base;
    require(sc_shape_body(&m,{85,22,31,15,-11,50,0},groomed.data(),n),"body fit");
    require(sc_groom(&m,{3,0,0,-1,100},groomed.data(),n),"fur fit");
    const int shape=profile(m.name);
    if (shape==SCMouthGecko || shape==SCMouthTurtle) checkCrown(m,base);
    if (shape>=0) exercise(m,{},base);
    for (int bits:{0,511,44,135,332,199,276,11}) {
        setting=bits;
        const auto val=[bits](int i){return bits&(1<<i)?100:-100;};
        const SCCreatorFace style{val(0),val(1),val(2),val(3),val(4),val(5),val(6),val(7),val(8)};
        exercise(m,style,bits==276 || bits==11 ? groomed : base);
    }
    auto invalid=base;
    const auto first=m.mesh.indices[m.mesh.parts[2].first];
    invalid[first].position[2]=std::numeric_limits<float>::infinity();
    const auto snapshot=invalid;
    require(!sc_creator_face(&m,{10,20,0,0,0,0,0,0,0},invalid.data(),n)
            && !std::memcmp(snapshot.data(),invalid.data(),n*sizeof(SCVertex)),
            "non-finite input committed a partial edit");
    require(!std::memcmp(m.mesh.vertices,base.data(),n*sizeof(SCVertex)),"edited original mesh");
}
} // namespace

int main(int argc,char **argv) {
    if (argc<2) return 2;
    for (int i=1;i<argc;++i) check(argv[i]);
    std::printf("CreatorFace PASS: %d models, %d designs, %d hinges, %d poses. "
                "Min eye, nose and join %.5f %.5f %.5f.\n",
                argc-1,designs,hinges,poses,minEye,minNose,minJoin);
}
