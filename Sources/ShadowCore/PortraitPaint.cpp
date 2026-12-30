// Direct coat painting. The saved address is a barycentric point on the
// template. Picking uses posed vertices, painting uses their fitted rest
// positions. Nothing here mutates a model, an animation or the coat's UVs.
#include "Model.hpp"
#include "SurfaceNose.hpp"
#include <cstring>
#include <limits>

namespace {
using shadow::V3;
using shadow::cross;
using shadow::dot;
using shadow::length;

constexpr int maxDabs = 4096;
constexpr int layers = 4;
constexpr int blocked = -1, omitted = -2;
constexpr double pi = 3.14159265358979323846;
V3 xyz(const float *v) { return {v[0],v[1],v[2]}; }
V3 unit(V3 v) { return v*(1./std::max(1.e-12,length(v))); }
double smooth(double a,double b,double v) {
    const double t=std::clamp((v-a)/(b-a),0.,1.);
    return t*t*(3-2*t);
}
V3 point(const float *m,V3 p) {
    return {m[0]*p.x+m[1]*p.y+m[2]*p.z+m[3],
            m[4]*p.x+m[5]*p.y+m[6]*p.z+m[7],
            m[8]*p.x+m[9]*p.y+m[10]*p.z+m[11]};
}
V3 along(const float *m,int i) { return {m[i],m[4+i],m[8+i]}; }
struct Plane {
    V3 origin{},axis{1,0,0};
    V3 reflect(V3 v) const { return v-axis*(2*dot(v,axis)); }
    V3 opposite(V3 p) const { return origin+reflect(p-origin); }
};

// Derive the adjusted socket from the fitted iris fan. This keeps the
// picker independent of the editor's settings and legacy head-width UI.
struct Socket {
    double x=.262,z=1.429,scale=1,width=1;
    void fit(const SCMesh &mesh,const SCVertex *fitted,const SCPart &part) {
        const int center=mesh.indices[part.first];
        const auto &v=mesh.vertices[center];
        if (v.uv[0]!=.5f || v.uv[1]!=.5f || (v.bones[0]!=8 && v.bones[0]!=9)) return;
        double dx=0,dz=0,fx=0,fz=0;
        for (uint32_t k=part.first;k<part.first+part.count;++k) {
            const int i=mesh.indices[k];
            const auto d=xyz(mesh.vertices[i].position)-xyz(v.position);
            const auto f=xyz(fitted[i].position)-xyz(fitted[center].position);
            dx=std::max(dx,std::abs(d.x)); dz=std::max(dz,std::abs(d.z));
            fx=std::max(fx,std::abs(f.x)); fz=std::max(fz,std::abs(f.z));
        }
        if (dx>.01 && dz>.01 && fz>.01) {
            x=fitted[center].position[0]; z=fitted[center].position[2];
            scale=std::clamp(fz/dz,.5,2.); width=std::clamp(fx/(dx*scale),.5,2.);
        }
    }
};

bool validMesh(const SCMesh &m) {
    return m.vertexCount>0 && m.vertexCount<=1000000 &&
           m.indexCount>=3 && m.indexCount<=6000000 && m.indexCount%3==0 &&
           m.partCount>=3 && m.partCount<=4096 &&
           m.boneCount>0 && m.boneCount<=SCBoneLimit &&
           m.vertices && m.indices && m.parts && m.paints;
}
bool validPose(const SCPortrait *p,int bones) {
    if (!p || p->boneCount<bones || p->boneCount>SCBoneLimit || !(p->span>0) ||
        !std::isfinite(p->span+p->yaw+p->elevation)) return false;
    for (int i=0;i<bones;++i)
        for (float k:p->skin[i]) if (!std::isfinite(k)) return false;
    return true;
}

// Orthonormal screen axes shared with poseVertex in Metal and Studio in
// Direct3D. Positive depth is closer to the viewer. The character anchor
// and span are applied by the caller, not accumulated into the skin.
struct Camera {
    V3 right,down,nearer;
    explicit Camera(const SCPortrait &p) {
        const double c=std::cos(p.yaw),s=std::sin(p.yaw);
        const double up=std::cos(p.elevation),tilt=std::sin(p.elevation);
        right={c,-s,0}; down={-s*tilt,-c*tilt,-up}; nearer={-s*up,-c*up,tilt};
    }
    V3 project(const SCVertex &v,const SCPortrait &p,bool canine,bool bunny,const Socket &eye) const {
        V3 q{},x=xyz(v.position);
        for (int i=0;i<4;++i)
            if (v.weights[i]) q=q+point(p.skin[v.bones[i]],x)*(v.weights[i]/255.);
        // The round-face shaders tuck a closing eye into the moving cheek.
        // Keep its occlusion in sync instead of leaving an invisible disk
        // blocking the far cheek during a turn.
        const int bone=v.bones[0];
        if (!canine && (bone==8 || bone==9 || bone==13 || bone==14)) {
            const double side=x.x>0?1.:-1.;
            const auto *head=p.skin[5];
            const auto hx=along(head,0),hy=along(head,1),hz=along(head,2);
            const double ratio=length(along(p.skin[side>0?8:13],2))/std::max(1.e-6,length(hz));
            const double across=x.x-side*eye.x;
            if (ratio<.96) {
                const double opening=smooth(.37,.977,ratio),tuck=1.-opening;
                const double a=across/((bunny?.1406:.146)*eye.width*eye.scale),v0=(x.z-eye.z)/eye.scale;
                const double r=std::hypot(a,v0/.148);
                const double crown=.025-.052*std::min(1.,a*a);
                V3 on=x;
                on.x-=eye.width*.0185*a*tuck*eye.scale;
                on.z=eye.z+eye.scale*(v0*(.122+.878*opening)+crown*tuck);
                on.y+=tuck*(.008-.027*r*r-.023*smooth(.98,1.12,r)+.105*v0-.77*v0*v0-.008*a*side);
                q=q+(point(head,on)-q)*(1-smooth(.535,.96,ratio));
            }
            const auto axis=unit(hx)*(side*(bunny?.515:.390))-unit(hy)*(bunny?.857:.921);
            const double facing=dot(axis,nearer);
            const double front=smooth(.04,.34,-dot(unit(hy),nearer));
            const double edge=front*(1.-smooth(.02,.55,facing));
            const double pitch=smooth(.24,.585,std::abs(dot(unit(hz),nearer)));
            const double tuck=1.-smooth(.07,.462,facing+(.33+.11*pitch)*front);
            q=q-((hx+hy*(side*(bunny?.36:.30)/eye.width))*(.43*across)+hx*(eye.width*side*.060))*edge
               +hy*(.016*(1-pitch)*edge+.142*tuck);
        }
        return {dot(q,right),dot(q,down),dot(q,nearer)};
    }
};

struct Pixel {
    float r=0,g=0,b=0,a=0;
    void over(Pixel v) {
        const float f=1-v.a;
        r=v.r+f*r; g=v.g+f*g; b=v.b+f*b; a=v.a+f*a;
    }
    void dab(int color,float strength,bool erase) {
        if (erase) {
            const float f=1-strength;
            r*=f; g*=f; b*=f; a*=f;
        } else {
            const float u=strength/255.f;
            over({(color>>16)*u,((color>>8)&255)*u,(color&255)*u,strength});
        }
    }
    void write(uint8_t *p) const {
        const auto byte=[](float c){return uint8_t(std::clamp(c*255.f+.5f,0.f,255.f));};
        p[0]=byte(r); p[1]=byte(g); p[2]=byte(b); p[3]=byte(a);
    }
};

// Signed distances in the stamp's tangent plane. Negative is inside.
// A five-point star is folded into one 36 degree half-wedge. The heart
// combines two circular lobes and their tangent sides down to a point.
double edge(int kind,double x,double y) {
    if (kind==0) return std::hypot(x,y)-1;
    if (kind==3) return std::max(std::hypot(x,y)-1,.736-std::hypot(x-.432,y+.122));
    x=std::abs(x);
    if (kind==1) {
        constexpr double radius=.502,lobe=.455,offset=.313;
        if (y>=radius*.7071067811865476-offset)
            return (x+y-lobe+offset)*.7071067811865476-radius;
        return std::min(std::hypot(x-lobe,y+offset)-radius,std::max(x-lobe,-offset-y));
    }
    const double t=std::abs(std::remainder(std::atan2(x,-y),2*pi/5)),r=std::hypot(x,y);
    const double u=r*std::sin(t),v=r*std::cos(t)-1;
    constexpr double dx=.2762590685774623,dy=-.6197620126437747;
    const double f=std::clamp((u*dx+v*dy)/(dx*dx+dy*dy),0.,1.);
    return std::copysign(std::hypot(u-f*dx,v-f*dy),dx*v-dy*u);
}

bool same(const SCDab &a,const SCDab &b) {
    return a.hit.triangle==b.hit.triangle && a.hit.u==b.hit.u && a.hit.v==b.hit.v &&
           a.radius==b.radius && a.opacity==b.opacity && a.softness==b.softness &&
           a.angle==b.angle && a.color==b.color && a.shape==b.shape &&
           a.mirror==b.mirror && a.erase==b.erase && a.layer==b.layer;
}

// The first cat's forehead uses long triangles. The ordinary vertex
// buffer cannot resolve a small crescent or freckle there. Only allocate
// this finer raster for designs with front-facing marks. UV in both
// renderers is ((rest.x+.80)/1.60, (2.40-rest.z)/1.60), origin top left.
constexpr int sidePixels=256,area=sidePixels*sidePixels;
constexpr double texel=1.60/sidePixels;
struct Detail {
    struct Sample {
        int triangle=-1;
        float y=0,nx=0,ny=0,nz=0;
        bool forbidden=false;
    };
    std::vector<Sample> surface=std::vector<Sample>(area);
    std::vector<float> coverage=std::vector<float>(area);
    std::vector<uint32_t> changed;
    static int index(double position) {
        return int(std::clamp(std::floor(position/texel),0.,double(sidePixels-1)));
    }
    static double x(int i) { return (i+.5)*texel-.80; }
    static double z(int i) { return 2.40-(i+.5)*texel; }
    void touch(int i,float weight) {
        if (!(weight>coverage[i])) return;
        if (!coverage[i]) changed.push_back(i);
        coverage[i]=weight;
    }
};

struct Layer {
    std::vector<Pixel> image,texels;
    std::vector<SCDab> strokes;
};
} // namespace

struct SCPaintSurface {
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices,offsets,neighbours;
    std::vector<int8_t> parts,faces;
    std::vector<uint8_t> protectedInk;
    std::vector<V3> view;
    SCPortrait cached{};
    int bones;
    bool canine,bunny;
    shadow::SurfaceNose markings;
    Socket eye;
    uint32_t firstHead=0;
    std::vector<std::array<float,3>> neutral;
    std::array<Plane,shadow::tailJoints> tail;
    int links=0;
    Layer layer[layers];
    std::unique_ptr<Detail> detail;
    // Reuse these allocations as stamps arrive. A stamp touching the
    // centre seam from both sides contributes at most once per vertex.
    std::vector<uint32_t> visited,queue,changed;
    std::vector<float> coverage;
    uint32_t generation=0;

    V3 pos(int i) const { return xyz(vertices[i].position); }
    V3 normal(int i) const { return xyz(vertices[i].normal); }
    bool feature(int part,V3 v) const {
        if (part!=2) return false;
        const double x=std::abs(v.x);
        if (markings && v.y < -1.25 && x<markings.halfWidth &&
            std::abs(v.z-markings.height)<.066) return true;
        if (canine)
            return v.y< -1.112 && x<.205 && v.z>=1.035 && v.z<=1.275;
        // The procedural kitten/rabbit nose and cleft are shaded directly
        // on the head. Reserve only the patch occupied across expressions.
        return v.y<-.93 && ((x<.103 && v.z>1.095 && v.z<1.252) ||
                           (x<.045 && v.z>=1.24 && v.z<1.32));
    }
    bool setup(const SCModel &model,const SCVertex *input) {
        const auto &mesh=model.mesh;
        bones=mesh.boneCount;
        canine=model.dog; bunny=model.species==SCSpeciesRabbit;
        markings=shadow::SurfaceNose::forModel(model);
        const int n=mesh.vertexCount;
        vertices.assign(input,input+n);
        for (const auto &v:vertices) {
            for (int i=0;i<4;++i) if (v.bones[i]>=bones) return false;
            for (int i=0;i<3;++i)
                if (!std::isfinite(v.position[i]) || !std::isfinite(v.normal[i]) ||
                    std::abs(v.position[i])>64 || std::abs(v.normal[i])>16) return false;
        }
        // The tail curls around to one side in the rest pose. Its local
        // symmetry plane follows each joint, rather than the centre of
        // the animal where there often is no matching tail surface.
        V3 side{1,0,0};
        for (int j=0;j<std::min<int>(model.tailLength,shadow::tailJoints);++j) {
            const int bone=model.rig.tail[j];
            if (bone<0 || bone>=bones) break;
            const auto &rest=model.rig.rest[bone];
            side=unit(side-rest.axes.y*dot(side,rest.axes.y));
            if (length(side)<.5) break;
            tail[links++]={rest.at+rest.axes.y*(.5*model.rig.length[bone]),side};
        }
        indices.assign(mesh.indices,mesh.indices+mesh.indexCount);
        for (auto i:indices) if (i>=uint32_t(n)) return false;
        parts.assign(n,blocked);
        faces.assign(indices.size()/3,omitted);
        protectedInk.assign(n,0);
        for (int i=0;i<mesh.partCount;++i) {
            const auto &p=mesh.parts[i];
            if (p.paint>=uint32_t(mesh.paintCount) || p.first%3 || p.count%3 ||
                uint64_t(p.first)+p.count>indices.size()) return false;
            if (!p.count) continue;
            const auto kind=mesh.paints[p.paint].kind;
            const int bone=vertices[indices[p.first]].bones[0];
            if (kind==SCPaintByMap && !canine) eye.fit(mesh,input,p);
            if (i==2 && input!=mesh.vertices) {
                // Keep address and feature validation stable when sculpting
                // the fitted head. Only this run needs neutral coordinates.
                const auto bounds=std::minmax_element(indices.begin()+p.first,indices.begin()+p.first+p.count);
                firstHead=*bounds.first;
                neutral.resize(*bounds.second-firstHead+1);
                for (size_t j=0;j<neutral.size();++j)
                    std::copy_n(mesh.vertices[firstHead+j].position,3,neutral[j].data());
            }
            if (kind==SCPaintFlat && (bone==6 || (!canine && (bone==11 || bone==16)))) continue;
            // Stock meshes put trunk, tail and head first. Separate ear
            // panels, where present, are the only additional coat runs.
            const bool ear=(i==4 || i==5) && (kind==SCPaintByAngle || kind==SCPaintDyed) &&
                           (bone==5 || bone==7 || bone==12);
            const int part=i<3 ? i : ear ? 3 : blocked;
            std::fill_n(faces.begin()+p.first/3,p.count/3,int8_t(part));
            for (uint32_t k=p.first;k<p.first+p.count;++k) {
                const auto id=indices[k];
                if (part<0 || feature(part,xyz(mesh.vertices[id].position))) protectedInk[id]=1;
                else parts[id]=int8_t(part);
            }
        }
        // Vertex adjacency makes brush travel local to a connected patch.
        // Separate ears or close front paws can overlap in the projection
        // without the stroke reaching the hidden surface.
        offsets.assign(n+1,0);
        for (size_t f=0;f<faces.size();++f)
            if (faces[f]>=0) for (int i=0;i<3;++i) ++offsets[indices[3*f+i]+1];
        for (int i=0;i<n;++i) offsets[i+1]+=offsets[i];
        neighbours.resize(offsets[n]);
        auto insert=offsets;
        for (size_t f=0;f<faces.size();++f)
            if (faces[f]>=0) for (int i=0;i<3;++i)
                neighbours[insert[indices[3*f+i]]++]=indices[3*f+(i+1)%3];
        visited.assign(n,0);
        coverage.assign(n,0);
        return true;
    }
    bool valid(SCPaintHit hit) const {
        return hit.triangle>=0 && size_t(hit.triangle)<faces.size() && faces[hit.triangle]>=0 &&
               hit.u>=0 && hit.v>=0 && hit.u+hit.v<=1.00001f;
    }
    V3 location(SCPaintHit h) const {
        auto ids=indices.data()+3*h.triangle;
        return pos(ids[0])*(1.-h.u-h.v)+pos(ids[1])*h.u+pos(ids[2])*h.v;
    }
    bool paintable(SCPaintHit h) const {
        if (!valid(h)) return false;
        auto ids=indices.data()+3*h.triangle;
        if (faces[h.triangle]==2) {
            const auto source=[&](uint32_t i) { return neutral.empty()?pos(i):xyz(neutral[i-firstHead].data()); };
            if (feature(2,source(ids[0])*(1.-h.u-h.v)+source(ids[1])*h.u+source(ids[2])*h.v)) return false;
        }
        return !protectedInk[ids[0]] || !protectedInk[ids[1]] || !protectedInk[ids[2]];
    }
    V3 direction(SCPaintHit h) const {
        auto ids=indices.data()+3*h.triangle;
        return unit(normal(ids[0])*(1.-h.u-h.v)+normal(ids[1])*h.u+normal(ids[2])*h.v);
    }
    bool pick(const SCPortrait &p,double x,double y,SCPaintHit &result) {
        if (view.empty() || cached.boneCount!=p.boneCount || cached.yaw!=p.yaw ||
            cached.elevation!=p.elevation || std::memcmp(cached.skin,p.skin,sizeof(float)*12*bones)) {
            const Camera camera(p);
            view.resize(vertices.size());
            for (size_t i=0;i<vertices.size();++i)
                view[i]=camera.project(vertices[i],p,canine,bunny,eye);
            cached=p;
        }
        x/=p.span; y/=p.span;
        double closest=-std::numeric_limits<double>::infinity();
        int found=-1;
        for (size_t f=0;f<faces.size();++f) {
            if (faces[f]==omitted) continue;
            auto ids=indices.data()+3*f;
            const auto &a=view[ids[0]],&b=view[ids[1]],&c=view[ids[2]];
            if (x<std::min({a.x,b.x,c.x}) || x>std::max({a.x,b.x,c.x}) ||
                y<std::min({a.y,b.y,c.y}) || y>std::max({a.y,b.y,c.y})) continue;
            const auto ab=b-a,ac=c-a;
            const double d=ab.x*ac.y-ab.y*ac.x;
            if (std::abs(d)<1.e-13) continue;
            const double u=((x-a.x)*ac.y-(y-a.y)*ac.x)/d;
            const double v=(ab.x*(y-a.y)-ab.y*(x-a.x))/d;
            if (u< -1.e-7 || v< -1.e-7 || u+v>1.0000001) continue;
            const double z=a.z+ab.z*u+ac.z*v;
            if (z<closest) continue;
            closest=z;
            found=int(f);
            result={found,float(std::clamp(u,0.,1.)),float(std::clamp(v,0.,1.))};
        }
        // Protected surfaces occlude paintable geometry behind them.
        return found>=0 && paintable(result);
    }

    // Lazy spatial bins are used only by the symmetry tool. Search for a
    // corresponding seed on the opposite side, then flood that patch only.
    static uint32_t bin(int x,int y,int z) {
        return (uint32_t(x)*73856093u ^ uint32_t(y)*19349663u ^ uint32_t(z)*83492791u)&32767;
    }
    std::vector<int> bins,next;
    Plane symmetry(int part,V3 at) const {
        if (part!=1 || !links) return {};
        V3 origin{},axis{};
        double sum=0;
        for (int i=0;i<links;++i) {
            const auto &link=tail[i];
            const auto delta=at-link.origin;
            const double d=.064+dot(delta,delta),weight=1./(d*d*d);
            origin=origin+link.origin*weight;
            axis=axis+link.axis*weight;
            sum+=weight;
        }
        return {origin*(1./sum),unit(axis)};
    }
    int opposite(int part,V3 center,V3 face) {
        constexpr double scale=9.;
        if (bins.empty()) {
            bins.assign(32768,-1);
            next.resize(vertices.size());
            for (size_t i=0;i<vertices.size();++i) {
                if (parts[i]<0 || protectedInk[i]) continue;
                const auto p=pos(int(i))*scale;
                auto &head=bins[bin(int(std::floor(p.x)),int(std::floor(p.y)),int(std::floor(p.z)))];
                next[i]=head;
                head=int(i);
            }
        }
        auto c=center*scale;
        const int x=int(std::floor(c.x)),y=int(std::floor(c.y)),z=int(std::floor(c.z));
        int seed=-1;
        double best=1./(scale*scale);
        for (int a=x-1;a<=x+1;++a)
            for (int b=y-1;b<=y+1;++b)
                for (int d=z-1;d<=z+1;++d)
                    for (int i=bins[bin(a,b,d)];i>=0;i=next[i]) {
                        if (parts[i]!=part || dot(normal(i),face)<.42) continue;
                        const auto v=pos(i)-center;
                        const double d2=dot(v,v);
                        if (d2<best) { best=d2; seed=i; }
                    }
        return seed;
    }
    void touch(int i,float alpha) {
        if (!(alpha>coverage[i])) return;
        if (!coverage[i]) changed.push_back(i);
        coverage[i]=alpha;
    }

    void mapFace() {
        detail=std::make_unique<Detail>();
        // One frontmost bind-space sample per texel. Retain triangle
        // ownership: an ear crossing the cheek cannot pick up cheek paint.
        for (size_t f=0;f<faces.size();++f) {
            if (faces[f]!=2) continue;
            auto ids=indices.data()+3*f;
            const auto a=pos(ids[0]),b=pos(ids[1]),c=pos(ids[2]);
            if (std::min({a.y,b.y,c.y})>-.78) continue;
            const auto r=b-a,h=c-a;
            const double det=r.x*h.z-r.z*h.x;
            if (std::abs(det)<1.e-13) continue;
            const int x0=Detail::index(.80+std::min({a.x,b.x,c.x}));
            const int x1=Detail::index(.80+std::max({a.x,b.x,c.x}));
            const int y0=Detail::index(2.40-std::max({a.z,b.z,c.z}));
            const int y1=Detail::index(2.40-std::min({a.z,b.z,c.z}));
            for (int j=y0;j<=y1;++j) for (int i=x0;i<=x1;++i) {
                const double x=Detail::x(i)-a.x,z=Detail::z(j)-a.z;
                const double u=(x*h.z-z*h.x)/det,v=(r.x*z-r.z*x)/det;
                if (u< -1.e-7 || v< -1.e-7 || u+v>1.0000001) continue;
                const double y=a.y+r.y*u+h.y*v;
                auto &sample=detail->surface[j*sidePixels+i];
                if (y>=sample.y) continue;
                const SCPaintHit hit{int32_t(f),float(std::max(0.,u)),float(std::max(0.,v))};
                const auto n=direction(hit);
                sample={int(f),float(y),float(n.x),float(n.y),float(n.z),!paintable(hit)};
            }
        }
    }

    void fineMark(SCDab d,V3 c,V3 n,V3 u,V3 v) {
        const double r=d.radius,bound=r*1.16+texel;
        if (c.y-bound>-.78 || std::abs(c.x)-bound>.72 || c.z-bound>2.20) return;
        if (!detail) mapFace();
        const double aa=.66*texel/r;
        const int x0=Detail::index(.80+c.x-bound),x1=Detail::index(.80+c.x+bound);
        const int y0=Detail::index(2.40-c.z-bound),y1=Detail::index(2.40-c.z+bound);
        for (int j=y0;j<=y1;++j) for (int i=x0;i<=x1;++i) {
            const int k=j*sidePixels+i;
            const auto &sample=detail->surface[k];
            if (sample.triangle<0 || sample.forbidden) continue;
            auto ids=indices.data()+3*sample.triangle;
            if (visited[ids[0]]!=generation && visited[ids[1]]!=generation &&
                visited[ids[2]]!=generation) continue;
            const V3 delta{Detail::x(i)-c.x,sample.y-c.y,Detail::z(j)-c.z};
            const double distance2=dot(delta,delta);
            if (distance2>bound*bound || std::abs(dot(delta,n))>.66*r+.012) continue;
            const double facing=dot(n,{sample.nx,sample.ny,sample.nz});
            if (facing<.07) continue;
            const double sd=d.shape==0 ? std::sqrt(distance2)/r-1 :
                             edge(d.shape,dot(delta,u)/r,dot(delta,v)/r);
            const double mask=(1-smooth(-aa-d.softness*(d.shape==0?.86:.35),aa,sd))*
                              smooth(.07,.33,facing);
            detail->touch(k,float(mask));
        }
    }

    void stamp(const SCDab &d) {
        const int part=faces[d.hit.triangle];
        auto ids=indices.data()+3*d.hit.triangle;
        const V3 center=location(d.hit);
        const V3 face=direction(d.hit);
        if (dot(face,face)<.5) return;
        const V3 right=unit(cross(std::abs(face.z)<.97 ? V3{0,0,1} : V3{0,1,0},face));
        const V3 down=cross(right,face);
        const double sine=std::sin(d.angle),cosine=std::cos(d.angle);
        const V3 horizontal=right*cosine+down*sine,vertical=down*cosine-right*sine;
        const double r=d.radius;
        const double aa=std::min(.39,(part==2?.022:.011)/r);
        const double reach=r*1.19+.014;
        const Plane plane=d.mirror ? symmetry(part,center) : Plane{};
        for (int side=0;side<=d.mirror;++side) {
            const V3 c=side?plane.opposite(center):center,n=side?plane.reflect(face):face;
            const V3 u=side?plane.reflect(horizontal):horizontal,v=side?plane.reflect(vertical):vertical;
            queue.clear();
            if (++generation==0) {
                std::fill(visited.begin(),visited.end(),0);
                generation=1;
            }
            const auto enqueue=[&](uint32_t i) {
                if (visited[i]==generation) return;
                visited[i]=generation;
                if (parts[i]==part && !protectedInk[i]) queue.push_back(i);
            };
            if (side) {
                const int seed=opposite(part,c,n);
                if (seed<0) continue;
                enqueue(seed);
            } else {
                for (int k=0;k<3;++k) enqueue(ids[k]);
            }
            int nearest=-1;
            double best=.09*.09;
            bool marked=false;
            for (size_t k=0;k<queue.size();++k) {
                const int i=queue[k];
                const auto delta=pos(i)-c;
                const double distance2=dot(delta,delta);
                const double facing=dot(n,normal(i));
                if (facing<.07) continue;
                if (distance2<best) { best=distance2;nearest=i; }
                if (distance2>reach*reach) continue;
                const double depth=dot(n,delta);
                if (std::abs(depth)>.66*r+.012) continue;
                for (auto j=offsets[i];j<offsets[i+1];++j) enqueue(neighbours[j]);
                const double sd=d.shape==0 ? std::sqrt(distance2)/r-1 :
                                 edge(d.shape,dot(delta,u)/r,dot(delta,v)/r);
                const double mask=(1-smooth(-aa-d.softness*(d.shape==0?.86:.35),aa,sd))*
                                  smooth(.07,.33,facing);
                if (mask>0) {
                    touch(i,float(mask));
                    marked=true;
                }
            }
            if (part==2) fineMark(d,c,n,u,v);
            // A very small round brush can fall between all three corners.
            // Keep tiny freckles visible without widening a whole stroke.
            if (!marked && nearest>=0 && d.shape==0)
                touch(nearest,float(std::clamp(r/std::max(r,std::sqrt(best)),.32,1.)));
        }
    }

    bool accepts(const SCDab &d) const {
        return paintable(d.hit) && d.radius>=.008f && d.radius<=.45f && d.opacity>=0 &&
               d.opacity<=1 && d.softness>=0 && d.softness<=1 && std::abs(d.angle)<=float(pi) &&
               d.color>=0 && d.color<=0xffffff && d.shape>=0 && d.shape<=3 &&
               unsigned(d.mirror)<=1 && unsigned(d.erase)<=1 && unsigned(d.layer)<layers;
    }

    void apply(const SCDab *dabs,int count,uint8_t *rgba) {
        // Append to the unchanged prefix of each independent layer.
        // Undo, deletion and stamp edits replay only the affected layer.
        for (int l=0;l<layers;++l) {
            auto &target=layer[l];
            size_t prefix=0;
            int n=0;
            for (;n<count;++n) {
                if (dabs[n].layer!=l) continue;
                if (prefix==target.strokes.size() || !same(dabs[n],target.strokes[prefix])) break;
                ++prefix;
            }
            if (prefix<target.strokes.size()) {
                target.image.clear();
                target.texels.clear();
                target.strokes.clear();
                n=0;
            }
            for (;n<count;++n) {
                const auto &d=dabs[n];
                if (d.layer!=l) continue;
                if (target.image.empty()) target.image.resize(vertices.size());
                target.strokes.push_back(d);
                if (d.opacity==0) continue;
                stamp(d);
                for (uint32_t i:changed) {
                    target.image[i].dab(d.color,d.opacity*coverage[i],d.erase);
                    coverage[i]=0;
                }
                changed.clear();
                if (detail && !detail->changed.empty()) {
                    if (target.texels.empty()) target.texels.resize(area);
                    for (uint32_t k:detail->changed) {
                        target.texels[k].dab(d.color,d.opacity*detail->coverage[k],d.erase);
                        detail->coverage[k]=0;
                    }
                    detail->changed.clear();
                }
            }
        }
        composite(rgba,false);
    }
    bool composite(uint8_t *rgba,bool fine) const {
        std::array<const Pixel*,layers> active{};
        int size=0;
        for (const auto &l:layer) {
            const auto &source=fine ? l.texels : l.image;
            if (!source.empty()) active[size++]=source.data();
        }
        if (!size) {
            if (!fine) std::memset(rgba,0,vertices.size()*4);
            return false;
        }
        const size_t total=fine ? area : vertices.size();
        for (size_t i=0;i<total;++i) {
            Pixel p=active[0][i];
            for (int l=1;l<size;++l) p.over(active[l][i]);
            p.write(rgba+i*4);
        }
        return true;
    }
};

uint64_t sc_paint_topology(const SCModel *model) {
    if (!model || !validMesh(model->mesh)) return 0;
    const auto &m=model->mesh;
    // Content identity, independent of the filename, palette, compiler
    // padding or whether the original .cat file was compressed.
    uint64_t hash=14695981039346656037ull;
    const auto feed=[&](uint32_t v) {
        for (int shift=0;shift<32;shift+=8)
            hash=(hash^uint8_t(v>>shift))*1099511628211ull;
    };
    feed(m.vertexCount); feed(m.indexCount); feed(m.partCount);
    for (int i=0;i<m.partCount;++i) {feed(m.parts[i].first);feed(m.parts[i].count);}
    for (int i=0;i<m.indexCount;++i) feed(m.indices[i]);
    for (int i=0;i<m.vertexCount;++i) {
        for (float x:m.vertices[i].position) {
            uint32_t bits;
            std::memcpy(&bits,&x,sizeof bits);
            feed(bits);
        }
    }
    return hash?hash:1;
}

SCPaintSurface *sc_paint_make(const SCModel *model,const SCVertex *fitted,int32_t count) {
    if (!model || !validMesh(model->mesh) || (fitted ? count!=model->mesh.vertexCount : count!=0))
        return nullptr;
    auto s=std::make_unique<SCPaintSurface>();
    return s->setup(*model,fitted?fitted:model->mesh.vertices) ? s.release() : nullptr;
}
void sc_paint_free(SCPaintSurface *s) { delete s; }

int32_t sc_paint_pick(SCPaintSurface *s,const SCPortrait *p,double x,double y,SCPaintHit *out) {
    if (!out) return 0;
    *out={-1,0,0};
    if (!s || !validPose(p,s->bones) || !std::isfinite(x+y)) return 0;
    SCPaintHit result{};
    if (!s->pick(*p,x,y,result)) return 0;
    *out=result;
    return 1;
}
int32_t sc_paint_project(SCPaintSurface *s,const SCPortrait *p,SCPaintHit hit,SCPoint *out) {
    if (!s || !out || !validPose(p,s->bones) || !s->valid(hit)) return 0;
    const Camera camera(*p);
    auto ids=s->indices.data()+3*hit.triangle;
    const auto at=[&](int j){return camera.project(s->vertices[ids[j]],*p,s->canine,s->bunny,s->eye);};
    const V3 v=at(0)*(1.-hit.u-hit.v)+at(1)*hit.u+at(2)*hit.v;
    *out={p->span*v.x,p->span*v.y};
    return std::isfinite(out->x+out->y);
}
int32_t sc_paint_accepts(SCPaintSurface *s,SCPaintHit hit) {
    return s && s->paintable(hit);
}
int32_t sc_paint_mirror(SCPaintSurface *s,const SCPortrait *p,SCPaintHit hit,SCPoint *out) {
    if (!s || !out || !validPose(p,s->bones) || !s->paintable(hit)) return 0;
    const auto part=s->faces[hit.triangle];
    const auto at=s->location(hit);
    const auto plane=s->symmetry(part,at);
    const auto center=plane.opposite(at);
    const int other=s->opposite(part,center,plane.reflect(s->direction(hit)));
    if (other<0) return 0;
    // Keep the ghost moving smoothly between adjacent vertices. Use the
    // opposite side's weights, so a lifted paw follows its own animation.
    auto sample=s->vertices[other];
    sample.position[0]=float(center.x);
    sample.position[1]=float(center.y);
    sample.position[2]=float(center.z);
    const auto q=Camera(*p).project(sample,*p,s->canine,s->bunny,s->eye);
    *out={q.x*p->span,q.y*p->span};
    return std::isfinite(out->x+out->y);
}
int32_t sc_paint_apply(SCPaintSurface *s,const SCDab *dabs,int32_t count,uint8_t *rgba,int32_t vertexCount) {
    if (!s || !rgba || size_t(vertexCount)!=s->vertices.size() || count<0 ||
        count>maxDabs || (count && !dabs)) return 0;
    for (int i=0;i<count;++i) if (!s->accepts(dabs[i])) return 0;
    s->apply(dabs,count,rgba);
    return 1;
}
int32_t sc_paint_detail(SCPaintSurface *s,uint8_t *out,int32_t bytes) {
    return s && s->detail && out && bytes==area*4 && s->composite(out,true);
}
