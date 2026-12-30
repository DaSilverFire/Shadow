// Raised facial features for the 48-joint animal templates. Fit only when
// editing the design. A draw uses ordinary dyed vertices and the skin palette.
#include "Model.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

struct SCFaceKit {
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices;
};

namespace {
using shadow::V3;
using shadow::cross;
using shadow::dot;
using shadow::length;
using shadow::detail::eased;
using RGB = int32_t;
constexpr int skull=5, chin=6, returnLip=48;
constexpr double pi=3.14159265358979323846;
constexpr RGB coffee=0x241a2a, ivory=0xfff6e3;

bool valid(SCFaceParts s) {
    for (int n:{s.eyes,s.nose,s.mouth}) if (n < -1 || n > 3) return false;
    for (int c:{s.iris,s.otherIris,s.noseTint,s.mouthTint}) if (c < -1 || c > 0xffffff) return false;
    const auto &a=s.sculpt;
    for (int v:{a.cheeks,a.muzzleWidth,a.muzzleLength,a.nose,a.eyeSpacing,a.eyeSize,a.eyeHeight,
                a.earSpread,a.earTilt}) if (v < -100 || v > 100) return false;
    return true;
}
V3 get(const float *p) { return {p[0],p[1],p[2]}; }
void store(float *p,V3 v) { p[0]=float(v.x); p[1]=float(v.y); p[2]=float(v.z); }
RGB mix(RGB a,RGB b,double t) {
    RGB result=0;
    t=std::clamp(t,0.,1.);
    for (int k:{0,8,16})
        result |= int(std::round((1-t)*((a>>k)&255)+t*((b>>k)&255)))<<k;
    return result;
}
double tone(RGB c) { return (.30*(c>>16)+.57*((c>>8)&255)+.13*(c&255))/255.; }

// At each sample find the actual front-facing contour, not a plane through
// the eyes. A small temporary grid bounds the work on long muzzles.
class Surface {
    static constexpr int cols=32,rows=24;
    std::array<std::vector<uint32_t>,cols*rows> cell;
    const SCMesh &mesh;
    const SCVertex *v;
    static int column(double x) { return std::clamp(int((x+.64)*25.),0,cols-1); }
    static int row(double z) { return std::clamp(int((z-.92)*25.),0,rows-1); }
    double cs,sn;
    V3 at(uint32_t i) const {
        const auto p=get(v[mesh.indices[i]].position);
        return sn ? V3{p.x*cs+p.y*sn,p.y*cs-p.x*sn,p.z} : p;
    }
public:
    RGB iris=0xe8ad44;
    double brightness=0.;
    bool ok=true;
    Surface(const SCMesh &mesh,const SCVertex *vertices,double angle=0.)
        :mesh(mesh),v(vertices),cs(std::cos(angle)),sn(std::sin(angle)) {
        const auto run=mesh.parts[2];
        if (!run.count || run.count%3) { ok=false;return; }
        const auto kind=mesh.paints[run.paint].kind;
        double hits=0;
        for (uint32_t offset=0;offset<run.count;offset+=3) {
            const auto i=run.first+offset;
            const auto a=at(i),b=at(i+1),c=at(i+2);
            if (std::min({a.y,b.y,c.y})>-.76 || std::min({a.z,b.z,c.z})>1.86) continue;
            const int left=column(std::min({a.x,b.x,c.x})),right=column(std::max({a.x,b.x,c.x}));
            const int bottom=row(std::min({a.z,b.z,c.z})),top=row(std::max({a.z,b.z,c.z}));
            for (int y=bottom;y<=top;++y)
                for (int x=left;x<=right;++x) cell[y*cols+x].push_back(i);
            if (!sn && (kind==SCPaintDyed || kind==SCPaintByAngle) && a.y< -1.05 && a.z<1.41 && std::abs(a.x)<.2) {
                const auto uv=v[mesh.indices[i]].uv;
                if (!std::isfinite(uv[0]+uv[1])) { ok=false;return; }
                brightness+=tone(int(std::clamp(uv[0],0.f,65535.f))*256+int(std::clamp(uv[1],0.f,255.f)));
                ++hits;
            }
        }
        if (sn) return; // Eye-only grids need no additional pigment samples.
        if (hits>0) brightness/=hits;
        // Sample the outer amber/blue ring of the original eye map.
        for (int i=3;i<mesh.partCount;++i) {
            const auto &part=mesh.parts[i];
            const auto &paint=mesh.paints[part.paint];
            if (paint.kind!=SCPaintByMap || !part.count || !mesh.pictures || mesh.pictureSide<=0 ||
                paint.picture>=uint32_t(mesh.pictureCount)) continue;
            const int bone=v[mesh.indices[part.first]].bones[0];
            if (bone!=8 && bone!=9) continue;
            const size_t dim=mesh.pictureSide;
            const auto rgb=mesh.pictures+4*((paint.picture*dim+dim/2)*dim+dim*9/10);
            iris=int(rgb[0])*65536+int(rgb[1])*256+int(rgb[2]);
            break;
        }
    }
    // A lateral socket needs a ray along its own normal. Keep the axis
    // through the fitted iris and return the sample in model coordinates.
    double lateral(double x,double y) const { return x*cs+y*sn; }
    V3 unturn(double x,double y,double z) const { return {x*cs-y*sn,x*sn+y*cs,z}; }
    double front(double x,double z,bool optional=false) {
        double y=10;
        for (const auto i:cell[row(z)*cols+column(x)]) {
            const V3 a=at(i),u=at(i+1)-a,w=at(i+2)-a;
            const double area=u.x*w.z-u.z*w.x;
            if (std::abs(area)<1.e-12) continue;
            const double b=((x-a.x)*w.z-(z-a.z)*w.x)/area;
            const double c=((z-a.z)*u.x-(x-a.x)*u.z)/area;
            if (b>=-1.e-6 && c>=-1.e-6 && b+c<=1.000001)
                y=std::min(y,a.y+b*u.y+c*w.y);
        }
        if (!optional && !(y<-.71)) ok=false;
        return y;
    }
};

struct Build {
    SCFaceKit &mesh;
    Surface &skin;
    SCFaceParts style;
    SCFaceFit fit;
    bool dog,rabbit;
    SCStudioDetail detail;
    std::unique_ptr<Surface> socket[2]{};
    double irisU[2]{};
    bool lateral=false;

    void sockets(const SCModel &model,const SCVertex *vertices) {
        // Match the socket directions in Art/Pipeline/Animals/pond.py.
        const double angle=model.species==SCSpeciesFerret && !std::strcmp(model.name,"Kiwi") ? .761 :
            model.species==SCSpeciesGuineaPig && !std::strcmp(model.name,"Shelly") ? .684 : 0.;
        lateral=angle!=0.;
        if (!lateral || !(style.eyes>0 || detail.lash || detail.brow)) return;
        for (int i:{0,1}) {
            const double sign=i?-1.:1., x=sign*fit.eyeX;
            socket[i]=std::make_unique<Surface>(model.mesh,vertices,sign*angle);
            irisU[i]=socket[i]->lateral(x,skin.front(x,fit.eyeZ));
        }
    }
    V3 eyeSurface(int i,double x,double z,bool optional=false) {
        if (!socket[i]) return {x,skin.front(x,z,optional),z};
        const double u=irisU[i]+(x-(i?-fit.eyeX:fit.eyeX));
        const double depth=socket[i]->front(u,z,optional);
        return depth<-.71 ? socket[i]->unturn(u,depth,z) : V3{x,10.,z};
    }

    uint32_t point(V3 p,int bone,RGB color) {
        const uint32_t index=uint32_t(mesh.vertices.size());
        SCVertex v{};
        store(v.position,p);
        v.bones[0]=uint8_t(bone);
        v.weights[0]=255;
        v.uv[0]=float(color>>8);
        v.uv[1]=float(color&255);
        mesh.vertices.push_back(v);
        return index;
    }
    void tri(uint32_t a,uint32_t b,uint32_t c) {
        mesh.indices.insert(mesh.indices.end(),{a,b,c});
        auto &v=mesh.vertices;
        const V3 p=get(v[a].position);
        const auto n=cross(get(v[b].position)-p,get(v[c].position)-p);
        for (auto i:{a,b,c}) store(v[i].normal,get(v[i].normal)+n);
    }
    // Close a sculpted front cap into the skin with a shallow skirt. Rings
    // start at the rear pole. The last pole sits at the highlight.
    template<class Vertex> void shell(int sides,int rings,Vertex emit) {
        uint32_t prior=0;
        for (int j=0;j<=rings;++j) {
            const auto row=uint32_t(mesh.vertices.size());
            for (int i=0;i<(!j || j==rings?1:sides);++i) {
                const double a=2*pi*i/sides;
                emit(j,std::cos(a),std::sin(a));
            }
            if (j>0) for (int i=0;i<sides;++i) {
                const int next=(i+1)%sides;
                if (j==1) tri(prior,row+next,row+i);
                else if (j==rings) tri(prior+i,prior+next,row);
                else {
                    tri(prior+i,prior+next,row+next);
                    tri(prior+i,row+next,row+i);
                }
            }
            prior=row;
        }
    }
    template<class Vertex> void ribbon(int steps,int across,Vertex emit) {
        for (int j=0;j<=steps;++j) {
            const auto row=uint32_t(mesh.vertices.size());
            for (int i=0;i<across;++i) emit(2.*j/steps-1.,double(i)/(across-1));
            if (!j) continue;
            for (int i=0;i<across-1;++i) {
                const uint32_t a=row-across+i,b=row+i;
                tri(a,a+1,b+1);
                tri(a,b+1,b);
            }
        }
    }

    void eye(int i) {
        const int cut=(i?detail.eyeR:detail.eyeL);
        const int shape=cut ? cut:style.eyes;
        const int lens=i?13:8, gaze=lens+1;
        const double sign=i?-1.:1.;
        const double cx=sign*fit.eyeX, cz=fit.eyeZ;
        const bool round=shape==1, almond=shape==3, square=shape==4, sleepy=shape==5;
        const double scale=fit.eyeScale*(dog?.895:1.);
        const double rx=scale*(almond?.157:round?.146:square?.134:sleepy?.151:.119);
        const double rz=scale*(almond?.126:round?.145:square?.138:sleepy?.122:.153);
        const RGB tint=i && style.otherIris>=0 ? style.otherIris : style.iris<0 ? skin.iris : style.iris;
        const RGB edge=0x201725;
        auto arch=[&](double u) { return almond?-.011*sign*u+.004*u*u:sleepy?-.039*sign*u-.010*u*u:0.; };
        // All strata share the same convex contour. The rim sits on the
        // socket, the dark pupil and the lights follow actual gaze.
        auto dome=[&](double u,double w) {
            const double x=cx+u*rx, z=cz+w*rz;
            const double v=w-arch(u)*scale/rz;
            auto p=eyeSurface(i,x,z);
            p.y=p.y-.009-.025*(1.-u*u-v*v);
            return p;
        };
        constexpr int rings=12;
        shell(40,rings,[&](int j,double a,double b) {
            constexpr double radius[rings+1]={0.,.73,.98,1.,.97,.90,.877,.75,.61,.46,.30,.15,0.};
            auto contour=[&](double x) {return square ? std::copysign(std::pow(std::abs(x),.674),x) : x;};
            const double u=contour(a)*radius[j];
            const double v=contour(b)*radius[j]*(almond?1-.205*u*u:1.)+arch(u)*scale/rz;
            V3 p=j<3 ? eyeSurface(i,cx+u*rx,cz+v*rz) : dome(u,v);
            if (j<3) p.y=p.y+.013+.020*(1-radius[j]);
            if (j==3) p.y+=.010;
            RGB color=edge;
            if (j>=6) color=round?mix(tint,edge,.06+.28*v):mix(ivory,0x9686a5,.10+.26*v);
            if (j==5 && almond && b<0) color=ivory;
            point(p,lens,color);
        });
        // Use a single domed iris with two narrow transitions so that the
        // pupil stays round at cursor scale, even on the pointed eye.
        const double irisX=almond?.597:round?.828:sleepy?.642:.772;
        const double irisZ=almond?.810:round?.828:.775;
        const double px=-sign*(almond?.066:.040);
        shell(detail.pupil ? 50:32,9,[&](int j,double a,double b) {
            constexpr double radius[]={0.,.93,1.,.954,.913,.836,.773,.721,.38,0.};
            double r=radius[j];
            // Alter the innermost rings only. Outer rings carry iris dye,
            // highlights and gaze whatever the shape of the pupil.
            if (j>4) {
                double extent=1.;
                switch (detail.pupil) {
                    case 1: extent=.39/std::hypot(a,b*.38); break;
                    case 2: extent=.86+.18*b-.46*std::max(0.,b)*std::exp(-17*a*a)
                                     -.12*std::max(0.,-b)*std::abs(a); break;
                    case 3: extent=.786+.246*std::cos(5.*std::atan2(a,b)); break;
                    case 4: extent=1.126; break;
                }
                r=j==5?.5*(.913+.773*extent):r*extent;
            }
            const double u=px+a*irisX*r,w=.012+b*irisZ*r;
            V3 p=dome(u,w);
            p.y+=j<2?.007:-.005-.005*(1-r*r);
            RGB color=round?mix(tint,edge,.06+.28*w):edge;
            if (j==4 || j==5 || j==6) {
                color=b<0 ? mix(tint,0xffeaa3,-b*.33) : mix(tint,edge,b*.70);
                if (j==6) color=mix(color,edge,.42);
            }
            if (j>6) color=0x181527;
            point(p,gaze,color);
        });
        for (int small=0;small<2;++small) {
            const double dx=small?.245:-.233, dz=small?-.159:.304;
            const double size=(small?.071:.160)*scale*.14;
            shell(14,5,[&](int j,double a,double b) {
                constexpr double ring[]={0.,.77,1.,.87,.58,0.};
                auto p=dome(px+dx*irisX/.75+a*ring[j]*size/rx,
                            dz*irisZ/.75+b*ring[j]*size/rz);
                p.y-=j<2?.005:.016+.004*(1.-ring[j]);
                point(p,gaze,small?0xffe7c3:0xfffdfa);
            });
        }
        // The curved closed lid is revealed as the cornea compresses.
        const RGB line=skin.brightness<.22 ? mix(tint,ivory,.43) : coffee;
        ribbon(26,5,[&](double t,double v) {
            const double x=cx+.77*rx*t;
            const double z=cz+scale*(.020-.034*t*t+(.011-.004*t*t)*(1.-2*v));
            auto p=eyeSurface(i,x,z);
            p.y=p.y-.006-.006*std::sin(pi*v);
            point(p,lens+3,line);
        });
    }

    void nose(const SCMesh &body,const SCVertex *v) {
        double w=.045*fit.noseScale,h=.031*fit.noseScale;
        double z0=rabbit?1.296:1.272;
        if (dog) {
            const auto &part=body.parts[3];
            double low=10,high=-10;
            w=0;
            for (uint32_t i=0;i<part.count;++i) {
                const V3 p=get(v[body.indices[part.first+i]].position);
                low=std::min(low,p.z);high=std::max(high,p.z);
                w=std::max(w,std::abs(p.x));
            }
            z0=.42*low+.58*high;h=(high-low)*.33;w*=.928;
        }
        const RGB color=style.noseTint>=0 ? style.noseTint : dog ? 0x392230 :
                         skin.brightness<.22?0xf69791:0x9e5056;
        const bool heart=style.nose==3;
        const double depth=dog?.066:.024;
        auto shape=[&](double u,double v) {
            const double taper=style.nose==1 ? 1 : 1+(heart?.45:.62)*v;
            const double notch=heart?.47*std::exp(-23*u*u)*std::max(0.,v):0;
            const double x=w*u*taper,z=z0+h*(v-notch+(style.nose==1?.065:.207)*u*u);
            return V3{x,skin.front(x,z),z};
        };
        shell(36,11,[&](int j,double a,double b) {
            constexpr double radius[]={0.,.72,.98,1.,.970,.912,.82,.70,.55,.37,.19,0.};
            const double r=radius[j];
            V3 p=shape(r*a,r*b);
            p.y+=j<3?.012:-.002-depth*std::sqrt(std::max(0.,1-r*r));
            point(p,skull,b<0 ? mix(color,coffee,-.43*b*r) : mix(color,ivory,b*.24*r));
        });
        shell(16,4,[&](int j,double a,double b) {
            constexpr double radius[]={0.,1.,.91,.62,0.};
            const double u=-.31+.167*a*radius[j],v=.38+.086*b*radius[j];
            V3 p=shape(u,v);
            p.y-=depth*std::sqrt(1-u*u-v*v)+(j==0?-.004:.005);
            point(p,skull,mix(color,ivory,.72));
        });
    }

    void mouth() {
        const int kind=style.mouth;
        double w=(dog?.137:rabbit?.086:.107)*fit.muzzleScale*(kind==3?1.18:kind==2?.89:1.);
        const double z0=dog?1.185:rabbit?1.235:1.214;
        // A smile wraps the front pad only, even on a long narrow muzzle.
        const double front=skin.front(0,z0);
        const double side=std::max(skin.front(w,z0),skin.front(-w,z0))-front;
        w*=1.-.32*eased(.064,.19,side);
        const double depth=dog?.078:rabbit?.052:.072;
        const RGB line=style.mouthTint>=0?style.mouthTint:skin.brightness<.22?0xf3b696:0x411f2f;
        const RGB throat=0x4f1b31,tongue=0xee7381;
        auto lip=[&](double x,double y,double z,double load,double end,RGB color) {
            // Fit each column along the front of this particular chin.
            // Joint 6 and the opposite-depth correction joint translate
            // equally downwards. Their blend follows the curved lower lip.
            const double fraction=load/.12;
            const double share=load>1.e-6 ? std::clamp((end-y)/(fraction*.60)+.5,0.,1.):.5;
            auto &q=mesh.vertices[point({x,y,z},skull,color)];
            const int total=int(std::round(255*fraction));
            q.bones[1]=chin;q.bones[2]=returnLip;
            q.weights[0]=uint8_t(255-total);
            q.weights[1]=uint8_t(std::round(total*share));
            q.weights[2]=uint8_t(total-q.weights[1]);
        };
        // Let the rim turn back into the chin. At extreme profile the
        // underside of a wide-open mouth is still continuous with the fur.
        ribbon(40,16,[&](double u,double t) {
            const double v=std::clamp((15*t-2.)/11.,0.,1.);
            const double lining=std::max(0.,(std::abs(15*t-7.5)-5.5)*.5);
            const double a=std::abs(u),x=w*u;
            const double corner=std::sqrt(std::max(0.,1.-u*u));
            const double arc=kind==2?.010*u*u-.019*std::sin(pi*a):kind==1?.028*u*u:.034*u*u;
            const double breadth=.003+.021*corner;
            const double z=z0+arc+(.5-v)*breadth;
            const double load=v*corner*depth;
            const double y=skin.front(x,z)-.005-.005*std::sin(pi*v);
            double end=skin.front(x,z-load)-.010;
            for (double q:{.33,.67}) {
                const double middle=skin.front(x,z-q*load)-.007;
                end=std::min(end,y+(middle-y)/q);
            }
            RGB color=line;
            const double inside=(v-.17)/.66;
            if (inside>0 && inside<1) {
                color=throat;
                if (kind!=3 && v>.64+.17*a) color=tongue;
            }
            const double fold=(.032+.032*v)*lining;
            lip(x,y+fold,z+lining*(v-.5)*.006,load,end+fold,lining>0?throat:color);
        });
        if (kind!=3) return;

        // A separate rounded tongue lies folded inside the closed smile.
        // As the jaw opens, its tip rolls forward beyond the lower lip.
        const double length=dog?.115:rabbit?.070:.096;
        shell(36,8,[&](int j,double a,double b) {
            constexpr double radius[]={0.,.80,.96,1.,.947,.801,.60,.32,0.};
            const double r=radius[j],u=r*a;
            const double down=.5-.5*r*b;
            const double x=.51*w*u*(1.+.18*(.5-down));
            const double z=z0-.002+.009*u*u+.007*r*b;
            const double load=.019+down*(length-.019);
            const double y0=skin.front(x,z);
            const double y=y0+.009+.008*std::max(0.,3.-j);
            const double rise=dog?.031:.019;
            const double end=y0-.005-rise*down-.009*(1-r*r)
                            +.030*std::max(0.,3.-j);
            RGB rose=mix(0x9c3046,0xff9190,.23+.70*down);
            if (j<=3) rose=mix(rose,throat,.56);
            else rose=mix(rose,throat,.26*eased(.17,0.,std::abs(u))*eased(.79,.31,down));
            lip(x,y,z,load,end,rose);
        });
    }
    #include "StudioLocks.inc"
    void normals() {
        for (auto &v:mesh.vertices) {
            const V3 n=get(v.normal);
            const double norm=length(n);
            store(v.normal,norm>1.e-16 ? n*(1./norm) : V3{0,-1,0});
        }
    }
};
} // namespace

SCFaceKit *sc_face_make(const SCModel *m,SCFaceParts s,const SCVertex *v,int32_t count,SCMemeMesh *out) {
    return sc_detail_face(m,s,{},v,count,out);
}

SCFaceKit *sc_detail_face(const SCModel *m,SCFaceParts s,SCStudioDetail d,const SCVertex *v,
                           int32_t count,SCMemeMesh *out) {
    if (!out) return nullptr;
    *out={};
    const bool milled=d.brow || d.lash || d.hair || d.mane || d.earTufts || d.cheekTufts;
    if (!m || !valid(s) || !sc_detail_valid(d,nullptr,0) || m->mesh.boneCount!=48 || m->mesh.partCount<4 ||
        (!milled && s.eyes<=0 && s.nose<=0 && s.mouth<=0)) return nullptr;
    const auto &mesh=m->mesh;
    if (!v && !count) { v=mesh.vertices; count=mesh.vertexCount; }
    if (!v || count!=mesh.vertexCount) return nullptr;
    for (int i=0;i<count;++i)
        for (float x:v[i].position) if (!std::isfinite(x) || std::abs(x)>20) return nullptr;
    auto kit=std::make_unique<SCFaceKit>();
    Surface surface(mesh,v);
    if (!surface.ok) return nullptr;
    const auto fit=sc_creator_face_fit(m,s.sculpt);
    Build build{*kit,surface,s,fit,m->dog,m->species==SCSpeciesRabbit,d};
    build.sockets(*m,v);
    if (s.eyes>0) for (int i=0;i<2;++i) build.eye(i);
    if (s.nose>0) build.nose(mesh,v);
    if (s.mouth>0) build.mouth();
    if (milled) build.groom(mesh,v);
    if (!surface.ok || kit->vertices.empty()) return nullptr;
    for (const auto &socket:build.socket) if (socket && !socket->ok) return nullptr;
    build.normals();
    out->vertices=kit->vertices.data();out->indices=kit->indices.data();
    out->vertexCount=int32_t(kit->vertices.size());out->indexCount=int32_t(kit->indices.size());
    return kit.release();
}

void sc_face_free(SCFaceKit *kit) { delete kit; }

void sc_face_pose(const SCModel *m,SCFaceParts s,SCPortrait *p) {
    if (!m || !p || !valid(s) || p->boneCount<48 || p->boneCount>SCBoneLimit) return;
    const auto *head=p->skin[skull];
    if (s.eyes>0) {
        const auto axis=[&](int b) {
            V3 a{head[b],head[b+4],head[b+8]};
            return a*(1./std::max(.00001,length(a)));
        };
        const V3 camera{-std::sin(p->yaw)*std::cos(p->elevation),
                        -std::cos(p->yaw)*std::cos(p->elevation),std::sin(p->elevation)};
        for (int j:{8,13}) {
            auto *eye=p->skin[j],*gaze=p->skin[j+1],*lid=p->skin[j+3];
            auto vertical=[](const float *a) { return length({a[2],a[6],a[10]}); };
            const double opening=vertical(eye)/std::max(.0001,vertical(head));
            // Retract the away-facing eye behind its cheek during turns.
            const double angle=m->species==SCSpeciesRabbit?.51:.395;
            const V3 face=axis(0)*(j==8?angle:-angle)-axis(1)*std::sqrt(1.-angle*angle);
            const double edge=eased(.43,.07,dot(face,camera));
            const double retreat=.020*eased(.99,.60,opening)+.065*eased(.61,.27,opening)+.104*edge;
            for (int k=0;k<12;++k) {
                lid[k]=head[k];
                gaze[k]=float(eye[k]+.64*(gaze[k]-eye[k]));
                if (k%4==3) {
                    const auto delta=float(head[k-2]*retreat);
                    eye[k]+=delta; gaze[k]+=delta;
                    lid[k]+=float(head[k-2]*.034*edge);
                }
            }
        }
    }
    if (s.mouth>0 && p->boneCount==48) {
        const double open=eased(.05,.95,p->face.jaw);
        const double round=eased(.11,.95,p->face.articulation)*open;
        for (int j:{chin,returnLip}) {
            auto *row=p->skin[j];
            const double y=(j==chin?.30:-.30)*open;
            for (int k:{0,4,8}) {
                row[k]=float(head[k]*(1.-.16*round));
                row[k+1]=head[k+1];
                row[k+2]=head[k+2];
                row[k+3]=float(head[k+3]+y*head[k+1]-.12*open*head[k+2]);
            }
        }
        p->boneCount=49;
    }
}
