// Four-paw creator. Edit one fitted copy, in the same bind space as the coat.
// Skin indices, UVs, paint addresses and all the original pivots are immutable.
#include "Model.hpp"
#include "SurfaceNose.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
using shadow::V3;
using shadow::cross;
using shadow::dot;
using shadow::detail::eased;

V3 read(const float *p) { return {p[0],p[1],p[2]}; }
void store(float *p,V3 v) { p[0]=float(v.x); p[1]=float(v.y); p[2]=float(v.z); }
double sq(double x) { return x*x; }
double signedAmount(int x) { return .01*std::clamp(x,-100,100); }

bool valid(SCCreatorFace f) {
    for (int a : {f.cheeks,f.muzzleWidth,f.muzzleLength,f.nose,f.eyeSpacing,f.eyeSize,
                  f.eyeHeight,f.earSpread,f.earTilt})
        if (a < -100 || a > 100) return false;
    return true;
}
bool ready(const SCModel *m) {
    return m && m->mesh.boneCount==48 && m->rig.head==5 && m->mesh.partCount>=9 &&
           m->mesh.vertices && m->mesh.parts && m->mesh.indices && m->mesh.paints;
}

// The iris fan starts at its centre. The artist positions it separately on
// each model: the guide's animation pivots alone don't locate the sockets.
struct Sockets {
    int centre[2]{-1,-1};
    explicit Sockets(const SCMesh &mesh) {
        for (int i=3;i<mesh.partCount;++i) {
            const auto &p=mesh.parts[i];
            if (!p.count || mesh.paints[p.paint].kind!=SCPaintByMap) continue;
            const auto j=mesh.indices[p.first];
            const auto &v=mesh.vertices[j];
            if (v.uv[0]!=.5f || v.uv[1]!=.5f) continue;
            if (v.bones[0]==8 || v.bones[0]==9) centre[0]=int(j);
            if (v.bones[0]==13 || v.bones[0]==14) centre[1]=int(j);
        }
    }
    explicit operator bool() const { return centre[0]>=0 && centre[1]>=0; }
};

SCFaceFit dimensions(const SCModel &m, SCCreatorFace s, V3 centre) {
    const bool bunny=m.species==SCSpeciesRabbit;
    // Keep the inner rim off the bridge and the lower rim above the nose.
    const double scale=1+(m.dog?.146:.158)*signedAmount(s.eyeSize);
    const double x=centre.x+(bunny?.057:m.dog?.042:.038)*signedAmount(s.eyeSpacing);
    const double z=centre.z+(m.dog?.049:.044)*signedAmount(s.eyeHeight);
    const double nose=1+(m.dog?.225:.44)*signedAmount(s.nose);
    const double width=1+(bunny?.173:m.dog?.206:.23)*signedAmount(s.muzzleWidth);
    return {float(x),float(z),float(scale),float(nose),float(width)};
}

struct Snout {
    double tip=0, width=0;
    V3 centre{};
    Snout(const SCModel &m,const SCVertex *v) {
        const auto &mesh=m.mesh;
        const auto &head=mesh.parts[2];
        for (uint32_t i=0;i<head.count;++i) {
            const auto p=read(v[mesh.indices[head.first+i]].position);
            if (std::abs(p.x)<.07 && p.z<1.33) tip=std::min(tip,p.y);
        }
        if (!m.dog) return;
        const auto &nose=mesh.parts[3];
        double nearY=10, farY=-10, low=10, high=-10;
        for (uint32_t i=0;i<nose.count;++i) {
            const auto p=read(v[mesh.indices[nose.first+i]].position);
            width=std::max(width,std::abs(p.x));
            nearY=std::min(nearY,p.y); farY=std::max(farY,p.y);
            low=std::min(low,p.z); high=std::max(high,p.z);
        }
        centre={0,(nearY+farY)*.5,(low+high)*.5};
    }
};

// A single socket transform applies to the inlaid eyes, catchlights, lids
// and the skin beneath them. Transporting the skin along with the inlays
// prevents a raised or wide eye from disappearing into a rounded cheek.
struct Face {
    V3 pivot;
    SCFaceFit fit;
    Snout snout;
    double reach, cheek, spread, tilt, crown, drop;
    bool dog, gecko, smoothCrown;
    shadow::SurfaceNose markings;
    Face(const SCModel &m,const SCVertex *v,SCCreatorFace s,int eye)
        : pivot(read(m.mesh.vertices[eye].position)),fit(dimensions(m,s,pivot)),
          snout(m,v),reach(signedAmount(s.muzzleLength)),cheek(signedAmount(s.cheeks)),
          spread(signedAmount(s.earSpread)),tilt(signedAmount(s.earTilt)),
          crown(std::clamp(m.earCrown-.045,1.99,2.43)),drop(m.earDrop),dog(m.dog),
          gecko(m.species==SCSpeciesFerret && !std::strcmp(m.name,"Kiwi")),
          smoothCrown(gecko || (m.species==SCSpeciesGuineaPig && !std::strcmp(m.name,"Shelly"))),
          markings(shadow::SurfaceNose::forModel(m)) {
        if (dog) {
            // Refit the split lip and tongue to the edited head. Short noses
            // and very narrow buttons must stay in the mouth solver's range.
            reach=std::clamp(reach*.106,snout.tip+1.364,snout.tip+1.877);
            if (snout.width>.06)
                fit.noseScale=float(std::clamp(snout.width*fit.noseScale,.063,.174)/snout.width);
        } else reach*=m.species==SCSpeciesRabbit?.048:.062;
    }
    V3 eyeShift(double a,double z) const {
        return {fit.eyeX-pivot.x+(fit.eyeScale-1)*(a-pivot.x),
                0,fit.eyeZ-pivot.z+(fit.eyeScale-1)*(z-pivot.z)};
    }
    V3 lens(V3 p) const {
        auto d=eyeShift(std::abs(p.x),p.z);
        if (p.x<0) d.x=-d.x;
        return p+d;
    }
    V3 nose(V3 p) const {
        V3 d=(p-snout.centre)*(fit.noseScale-1);
        // Follow the head exactly at bridge height. Scaling only the outer
        // side of the button leaves the embedded back attached even on a
        // long muzzle with a small nose.
        d.y=d.y*.59*eased(.014,-.035,p.y-snout.centre.y)
            -reach*eased(1.524,1.247,snout.centre.z);
        return p+d;
    }
    V3 ear(V3 p, bool separate) const {
        const double a=std::abs(p.x);
        if (smoothCrown && !separate) {
            // The upper skull sits much lower than a raised ear. Blend into
            // the back of the head and stay behind the lateral eye sockets.
            const double top=eased(1.452,1.724,p.z)*eased(-1.18,-.91,p.y);
            const double side=p.x<0 ? -1. : 1.;
            return {p.x+side*.055*spread*top*eased(0.,.31,a),
                    p.y-.031*tilt*top,p.z+.042*tilt*top};
        }
        // A spaniel's cut hangs below its socket, whereas a pointed ear
        // extends above it. Keep a broad transition at the welded root.
        const double longEar=separate ? drop : 0.;
        const double high=eased(1.693,crown,p.z)*eased(0.,.298,a);
        const double low=eased(1.919,1.166,p.z)*eased(.308,.640,a);
        const double influence=high+(low-high)*longEar;
        const double width=separate?.090:std::min(.107,.060+.105*(crown-1.99));
        const double side=p.x<0?-1.:1.;
        const double lever=separate?.133:std::min(.174,.068+.175*(crown-1.99));
        return {p.x+side*influence*width*spread,p.y-lever*influence*tilt,
                p.z+influence*(.23*tilt*(p.y+.664)-.025*(1.-2.*longEar)*sq(tilt))};
    }
    V3 skull(V3 p) const {
        const double x=std::abs(p.x), side=p.x<0?-1.:1.;
        const double z=p.z;
        auto q=ear(p,false);
        if (z>=1.894 && !gecko) return q;
        const double dx=x-pivot.x, dz=z-pivot.z;
        const double reachX=x/std::max(.10,pivot.x-(dog?.139:.149));
        const double inner=reachX<.75 ? reachX : 1.-sq(std::max(0.,1.25-reachX));
        const double socket=eased(-.686,-1.015,p.y)*eased(.430,.167,std::abs(dx))*
            eased(.340,.099,std::abs(dz))*inner;
        const auto d=eyeShift(x,z);
        q.x+=side*socket*d.x;
        q.z+=socket*d.z;
        const double cheekArea=eased(.365,.657,x)*eased(1.010,1.285,z)*
            eased(1.755,1.322,z)*eased(-.177,-.558,p.y);
        q.x+=side*.091*cheek*cheekArea;
        q.z-=.021*cheek*cheekArea;
        const double bridge=eased(dog?1.524:1.468,dog?1.247:1.156,z);
        const double out=eased(snout.tip+(dog?.44:.30),snout.tip+.076,p.y);
        const double pads=eased(dog?.377:.338,dog?.126:.095,x);
        const double snoutWeight=bridge*out*pads;
        q.x+=p.x*(fit.muzzleScale-1.)*snoutWeight;
        q.y-=reach*snoutWeight;
        if (!dog) {
            // The visible cat/rabbit nose is a surface expression. A small
            // relief follows the same centre used by the shader.
            const double centre=pivot.x>.30?1.291:1.263;
            q.y-=.038*(fit.noseScale-1.)*eased(.090,.012,std::abs(z-centre))*eased(.105,0,x)*out;
        }
        if (markings) {
            // Scale the two nostrils around their common center without
            // moving the underlying bridge into view.
            const double weight=eased(markings.halfWidth+.12,markings.halfWidth-.04,x)
                *eased(.14,.045,std::abs(z-markings.height))*out;
            q.x+=p.x*.65*(fit.noseScale-1.)*weight;
            q.z+=(z-markings.height)*(fit.noseScale-1.)*weight;
        }
        if (gecko) {
            // The gecko's large lenses wrap around the sides of its skull.
            // Carry the socket with the lens. Let the cheek, jaw and crown
            // edit fade out before they can lift the skin through the eye.
            const double radius=sq(dx)+sq(dz)+sq(p.y-pivot.y);
            const double keep=eased(.544,.259,std::sqrt(radius))*eased(.228,.408,x);
            q=q+(lens(p)-q)*keep;
        }
        return q;
    }
};

// Inverse-transpose shading from a local differential preserves the smooth
// normals on either side of a UV or dye seam without retessellating.
template<class Warp> void apply(SCVertex &v,Warp warp) {
    const auto p=read(v.position),q=warp(p);
    if (p.x==q.x && p.y==q.y && p.z==q.z) return;
    constexpr double h=.00025;
    const auto x=warp(p+V3{h,0,0})-warp(p-V3{h,0,0});
    const auto y=warp(p+V3{0,h,0})-warp(p-V3{0,h,0});
    const auto z=warp(p+V3{0,0,h})-warp(p-V3{0,0,h});
    const auto n=read(v.normal);
    const auto adjusted=cross(y,z)*n.x+cross(z,x)*n.y+cross(x,y)*n.z;
    const double norm=shadow::length(adjusted);
    if (norm>1.e-13) store(v.normal,adjusted*(1./norm));
    store(v.position,q);
}

// Each affected run occupies a compact range of vertices. The eye rim and
// iris can share a row: never fit that row twice.
struct Range {
    uint32_t first=UINT32_MAX, end=0;
    void add(const SCMesh &mesh,const SCPart &part) {
        if (!part.count) return;
        const auto at=mesh.indices+part.first;
        const auto limits=std::minmax_element(at,at+part.count);
        first=std::min(first,*limits.first);
        end=std::max(end,*limits.second+1);
    }
    bool owns(uint32_t i) const { return first<=i && i<end; }
};

V3 skin(const SCVertex &v,const SCPortrait &pose) {
    const auto r=read(v.position);
    V3 result{};
    for (int k=0;k<4;++k) {
        if (!v.weights[k]) continue;
        const auto m=pose.skin[v.bones[k]];
        result=result+V3{dot(read(m),r)+m[3],dot(read(m+4),r)+m[7],dot(read(m+8),r)+m[11]}
                    *(v.weights[k]/255.);
    }
    return result;
}
} // namespace

SCFaceFit sc_creator_face_fit(const SCModel *model,SCCreatorFace f) {
    if (ready(model)) {
        const Sockets sockets(model->mesh);
        if (sockets) return dimensions(*model,f,read(model->mesh.vertices[sockets.centre[0]].position));
    }
    return {.262f,1.429f,1,1,1};
}

int32_t sc_creator_face(const SCModel *model,SCCreatorFace f,SCVertex *v,int32_t count) {
    if (!ready(model) || !v || v==model->mesh.vertices || count!=model->mesh.vertexCount || !valid(f))
        return 0;
    if (!f.cheeks && !f.muzzleWidth && !f.muzzleLength && !f.nose && !f.eyeSize &&
        !f.eyeSpacing && !f.eyeHeight && !f.earSpread && !f.earTilt) return 1;
    const auto &mesh=model->mesh;
    const Sockets sockets(mesh);
    if (!sockets) return 0;
    Range head,nose,ears;
    head.add(mesh,mesh.parts[2]);
    if (model->dog) {
        nose.add(mesh,mesh.parts[3]);
        for (int i=4;i<mesh.partCount && mesh.paints[mesh.parts[i].paint].kind==SCPaintDyed;++i)
            ears.add(mesh,mesh.parts[i]);
    }
    for (int i=0;i<count;++i) {
        const auto joint=v[i].bones[0];
        if (joint<5 || joint>16) continue;
        for (float x:v[i].position) if (!std::isfinite(x) || std::abs(x)>20) return 0;
        for (float x:v[i].normal) if (!std::isfinite(x)) return 0;
    }
    const Face face(*model,v,f,sockets.centre[0]);
    for (int i=0;i<count;++i) {
        auto &pt=v[i];
        const auto joint=pt.bones[0];
        if (joint<5 || joint>16) continue;
        if (joint==8 || joint==9 || joint==10 || joint==11 || joint>=13)
            apply(pt,[&](V3 p){return face.lens(p);});
        else if (head.owns(i) || joint==6)
            apply(pt,[&](V3 p){return face.skull(p);});
        else if (nose.owns(i))
            apply(pt,[&](V3 p){return face.nose(p);});
        else if (ears.owns(i))
            apply(pt,[&](V3 p){return face.ear(p,true);});
    }
    return 1;
}

void sc_creator_face_pose(const SCModel *model,SCCreatorFace f,SCPortrait *pose) {
    if (!ready(model) || !pose || (!f.eyeHeight && !f.eyeSpacing && !f.eyeSize) ||
        pose->boneCount<17 || pose->boneCount>SCBoneLimit || !valid(f)) return;
    const Sockets sockets(model->mesh);
    if (!sockets) return;
    const auto pivot=read(model->mesh.vertices[sockets.centre[0]].position);
    const auto fit=dimensions(*model,f,pivot);
    const auto &rig=model->rig;
    // Move each blink/gaze pivot by precisely the same transformation as
    // its vertices. A closed eye must meet the new lid, not the old one.
    for (int side=0;side<2;++side) {
        const double sign=side?-1.:1.;
        for (int joint:{rig.eye[side],rig.gaze[side],rig.lid[side],rig.swirl[side]}) {
            if (joint<0 || joint>=pose->boneCount) continue;
            const V3 original=rig.rest[joint].at;
            const V3 travel{sign*(fit.eyeX-pivot.x)+(fit.eyeScale-1.)*(original.x-sign*pivot.x),
                            0,fit.eyeZ-pivot.z+(fit.eyeScale-1.)*(original.z-pivot.z)};
            for (int k:{0,4,8}) {
                auto row=pose->skin[joint]+k;
                row[3]+=float(dot(read(pose->skin[rig.head]+k)-read(row),travel));
            }
        }
    }
}

int32_t sc_creator_face_points(const SCModel *model,const SCVertex *fitted,int32_t count,
                               const SCPortrait *pose,SCFacePoints *out) {
    if (!out) return 0;
    *out={};
    if (!ready(model) || !fitted || count!=model->mesh.vertexCount || !pose ||
        pose->boneCount<17 || pose->boneCount>SCBoneLimit || !(pose->span>0) ||
        !std::isfinite(pose->span+pose->yaw+pose->elevation)) return 0;
    const auto &mesh=model->mesh;
    const Sockets sockets(mesh);
    if (!sockets) return 0;

    // Select an exposed vertex on each fitted feature rather than moving
    // screen-space controls by a fixed number of pixels. A dropped ear's
    // useful drag point is at the bottom, opposite a rabbit's ear tip.
    // Score the template, then pose the corresponding fitted vertex. This
    // keeps the chosen triangle stable throughout a drag or a coat change.
    struct Pick {
        const SCVertex *at=nullptr;
        double score=-1.e10;
        void prefer(const SCVertex &v,double merit) {
            if (merit>score) { at=&v; score=merit; }
        }
    } ears[2],cheeks[2],muzzle[2],nose;
    const double wide=model->dog?.16:.111;
    const auto markings=shadow::SurfaceNose::forModel(*model);
    const double tipZ=markings ? markings.height : model->species==SCSpeciesRabbit?1.291:1.263;
    const double muzzleZ=model->dog?1.230:tipZ-.035;
    for (int i=0;i<count;++i) {
        const auto &v=fitted[i];
        const int joint=v.bones[0];
        if (joint<5 || joint>16) continue;
        for (float value:v.position) if (!std::isfinite(value)) return 0;
        const auto p=read(mesh.vertices[i].position);
        if (joint==7 || joint==12) {
            const int side=joint==12;
            ears[side].prefer(v,(1.-2.*model->earDrop)*p.z-.27*p.y+.25*std::abs(p.x));
        }
    }
    // Earless rigs still deform the crown in Face::ear. Select a point
    // on each upper temple using the same bind geometry on every edit.
    // A single missing ear on an otherwise eared rig remains invalid.
    const bool crown = !ears[0].at && !ears[1].at;
    for (int k=2;k<=(model->dog && !markings?3:2);++k) {
        const auto part=mesh.parts[k];
        for (uint32_t j=0;j<part.count;++j) {
            const auto index=mesh.indices[part.first+j];
            const auto &v=fitted[index];
            const auto p=read(mesh.vertices[index].position);
            if (k==3) { nose.prefer(v,-p.y-3*sq(p.x)); continue; }
            const int i=p.x<0;
            const double a=std::abs(p.x);
            if (crown && a>.12 && v.bones[0]==model->rig.head)
                ears[i].prefer(v,p.z-2.*sq(p.y+.765)-4.*sq(a-.36));
            cheeks[i].prefer(v,a-.50*p.y-5*sq(p.z-1.297));
            muzzle[i].prefer(v,-p.y-11*sq(a-wide)-11*sq(p.z-muzzleZ));
            if (!model->dog || markings) nose.prefer(v,-p.y-32*sq(p.x)-32*sq(p.z-tipZ));
        }
    }
    const double c=std::cos(pose->yaw),s=std::sin(pose->yaw);
    const double up=std::cos(pose->elevation),front=std::sin(pose->elevation);
    const auto project=[&](const SCVertex *v,SCPoint &screen) {
        if (!v) return false;
        for (int k=0;k<4;++k)
            if (v->weights[k] && v->bones[k]>=pose->boneCount) return false;
        const V3 p=skin(*v,*pose);
        screen={pose->span*(p.x*c-p.y*s),-pose->span*((p.x*s+p.y*c)*front+p.z*up)};
        return std::isfinite(screen.x) && std::isfinite(screen.y);
    };
    SCFacePoints points{};
    for (int i=0;i<2;++i) {
        if (!project(&fitted[sockets.centre[i]],points.eyes[i]) ||
            !project(ears[i].at,points.ears[i]) || !project(cheeks[i].at,points.cheeks[i]) ||
            !project(muzzle[i].at,points.muzzle[i])) return 0;
    }
    if (!project(nose.at,points.nose)) return 0;
    *out=points;
    return 1;
}
