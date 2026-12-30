// Local parts for Shadow's 48-joint pets. Build on the fitted rest mesh once.
// The resulting dyed triangle list needs only the ordinary pet skinning pass.
#include "Model.hpp"
#include <iterator>

struct StudioCanvas {
    uint32_t start=0,end=0;
    double x=0,z=0,w=0,h=0;
    double side=1;
    SCPoint coordinates(shadow::V3 p) const {return {(p.x-x)*side/w,(p.z-z)/h};}
};
struct SCWearKit {
    StudioCanvas panel[5]{};
    SCVertex anchor[SCDecalLimit]{};
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices;
};

namespace {
using shadow::V3;
using shadow::cross;
using shadow::dot;
using shadow::length;
using RGB = int32_t;
constexpr double tau = 6.283185307179586;
constexpr RGB brass = 0xf6bc54, caramel = 0xae5e2d, cream = 0xffedc1;
constexpr int samples = 48;

V3 point(const SCVertex &p) { return {p.position[0],p.position[1],p.position[2]}; }
V3 unit(V3 v) { return v*(1./std::max(length(v),1.e-15)); }
double soft(double a,double exponent) {
    return std::copysign(std::pow(std::abs(a),exponent),a);
}
RGB mix(RGB a, RGB b, double t) {
    RGB value = 0;
    for (int k : {0,8,16})
        value |= int(std::round((a>>k & 255)*(1.-t)+(b>>k & 255)*t)) << k;
    return value;
}
RGB shadowed(RGB c,double t=.24) { return mix(c,0x160f2b,t); }
RGB lit(RGB c,double t=.24) { return mix(c,0xfff2d5,t); }

// In local view space x points right, -y faces the viewer, z points up.
// A backpack is viewed from the rear. A turn is clockwise on screen.
struct Frame {
    V3 origin;
    double scale = 1, roll = 0, pitch = 0;
    int side = 1;
    V3 place(V3 p) const {
        double c=std::cos(roll), s=std::sin(roll);
        double x=c*p.x+s*p.z, z=c*p.z-s*p.x;
        c=std::cos(pitch); s=std::sin(pitch);
        return origin + V3{x*side,(p.y*c-z*s)*side,p.y*s+z*c}*scale;
    }
};

struct Eye {
    double left=9,right=-9,low=9,high=-9,front=9;
    void include(V3 p) {
        left=std::min(left,p.x);
        right=std::max(right,p.x);
        low=std::min(low,p.z);
        high=std::max(high,p.z);
        front=std::min(front,p.y);
    }
    double x() const { return (left+right)*.5; }
    double z() const { return (low+high)*.5; }
};

struct Section {
    double distance=99,radius=0;
    const SCVertex *skin=nullptr;
};

struct Fit {
    double crown=0, back=0, face=0, width=0;
    Eye eyes[2];
    Section neck[samples];
    static constexpr double c=.860742, s=.509041;
    static constexpr V3 center{0,-.459,1.046};

    // Sample the actual coat at evenly spaced angles around an oblique
    // plane from the breast to the nape. Preserve each station's binding.
    void scan(const SCVertex &v) {
        V3 d=point(v)-center;
        double along=c*d.y+s*d.z, across=c*d.z-s*d.y;
        if (std::abs(across)>.175) return;
        double r=std::sqrt(d.x*d.x+along*along);
        if (r<.16 || r>1.48) return;
        double u=std::atan2(d.x,-along)*samples/tau;
        int k=int(std::round(u));
        double delta=(k-u)*tau/samples*r;
        auto &slot=neck[(k+samples)%samples];
        double distance=delta*delta+across*across;
        if (distance<slot.distance) slot={distance,r,&v};
    }

    // When a decoration is worn without a base, hit-test the visible fur
    // instead of leaving it suspended where a cap or bag would have been.
    // Use X/Z on the face and bib, X/Y over the spine.
    V3 pin(const SCMesh &mesh,const SCVertex *v,int mount,double x,double h,
           const SCVertex *&fastener) const {
        bool top=mount==SCWearBackpack;
        const auto &part=mesh.parts[(top || mount==SCWearCollar) ? 0 : 2];
        double best=-9, nearest=1.e9;
        V3 fallback{};
        for (uint32_t i=0;i+2<part.count;i+=3) {
            auto vertex=[&](int j) { return point(v[mesh.indices[part.first+i+j]]); };
            const auto a=vertex(0), b=vertex(1), c=vertex(2);
            auto height=[&](V3 p){return top ? p.y:p.z;};
            auto z=height(a);
            auto dist=(x-a.x)*(x-a.x)+(h-z)*(h-z);
            if (dist<nearest && (top ? a.z>.70 : a.y<-.42)) {
                if (best<0) fastener=v+mesh.indices[part.first+i];
                fallback=a;
                nearest=dist;
            }
            if (std::min({a.x,b.x,c.x})>x || std::max({a.x,b.x,c.x})<x ||
                std::min({z,height(b),height(c)})>h || std::max({z,height(b),height(c)})<h)
                continue;
            auto u=b-a, w=c-a;
            double det=u.x*height(w)-w.x*height(u);
            if (std::abs(det)<1.e-12) continue;
            double i1=((x-a.x)*height(w)-(h-z)*w.x)/det;
            double i2=((h-z)*u.x-(x-a.x)*height(u))/det;
            if (i1<-.00001 || i2<-.00001 || i1+i2>1.00001) continue;
            auto hit=a+u*i1+w*i2;
            double distance=top ? hit.z : -hit.y;
            if (distance>best) {
                best=distance;
                int j=1.-i1-i2>=std::max(i1,i2) ? 0 : i1>=i2 ? 1 : 2;
                fastener=v+mesh.indices[part.first+i+j];
            }
        }
        if (best<0) return fallback;
        return top ? V3{x,h,best} : V3{x,-best,h};
    }

    bool take(const SCModel &m, const SCVertex *v) {
        const auto &mesh=m.mesh;
        if (mesh.partCount<8 || mesh.boneCount!=48 || !mesh.indices || !mesh.parts || !mesh.paints ||
            m.rig.head!=5 || m.rig.chest!=3 || m.rig.spine!=2) return false;
        for (int i=0;i<mesh.vertexCount;++i) {
            const auto &x=v[i];
            for (float p:x.position) if (!(std::abs(p)<8.f)) return false;
            int total=0;
            for (int j=0;j<4;++j) {
                if (x.bones[j]>=48) return false;
                total+=x.weights[j];
            }
            if (total!=255) return false;
            if (x.bones[0]>=1 && x.bones[0]<=4) scan(x);
        }
        for (int i=0;i<mesh.partCount;++i) {
            const auto &part=mesh.parts[i];
            if (part.paint>=uint32_t(mesh.paintCount) || part.first>uint32_t(mesh.indexCount) ||
                part.count>uint32_t(mesh.indexCount)-part.first) return false;
            const auto &paint=mesh.paints[part.paint];
            const bool eye=paint.kind==SCPaintByMap && paint.picture==1;
            if (i!=0 && i!=2 && !eye) continue;
            for (uint32_t j=0;j<part.count;++j) {
                uint32_t k=mesh.indices[part.first+j];
                if (k>=uint32_t(mesh.vertexCount)) return false;
                auto p=point(v[k]);
                if (i==0) {
                    if (std::abs(p.x)<.075 && std::abs(p.y-.21)<.107) back=std::max(back,p.z);
                } else if (i==2 && v[k].bones[0]==5) {
                    if (std::abs(p.x)<.113 && std::abs(p.y+.75)<.134) crown=std::max(crown,p.z);
                    if (std::abs(p.x)<.10 && p.z>1.32 && p.z<1.62) face=std::min(face,p.y);
                    if (p.z>1.4 && p.z<1.8) width=std::max(width,std::abs(p.x));
                } else if (eye) {
                    for (int side : {0,1}) if (v[k].bones[0]==m.rig.eye[side]) eyes[side].include(p);
                }
            }
        }
        for (auto &r:neck) if (!r.skin || r.distance>.03) return false;
        for (auto &e:eyes)
            if (e.left>=e.right || e.low>=e.high || e.front > -.84 || e.front < -1.81 ||
                std::abs(e.x())>.60 || e.z()<1.03 || e.z()>1.92) return false;
        return eyes[0].x()>.12 && eyes[1].x()<-.12 && width>.39 && width<1.5 &&
               crown>1.63 && crown<2.64 && back>.88 && back<2.15 && face<-.86 && face>-2.25;
    }
};

struct Sculpt {
    SCWearKit &kit;
    Frame frame;
    uint8_t joint;
    const SCVertex *fastener=nullptr;
    using Index=uint32_t;
    Index vertex(V3 pos,RGB color,const SCVertex *weights=nullptr) {
        auto p=frame.place(pos);
        SCVertex v{{float(p.x),float(p.y),float(p.z)}, {}, {float(color>>8),float(color&255)},
                   {joint,0,0,0},{255,0,0,0}};
        if (!weights) weights=fastener;
        if (weights) for (int j=0;j<4;++j) {
            v.bones[j]=weights->bones[j];
            v.weights[j]=weights->weights[j];
        }
        kit.vertices.push_back(v);
        return Index(kit.vertices.size()-1);
    }
    void triangle(Index a,Index b,Index c) {
        auto &v=kit.vertices;
        auto n=unit(cross(point(v[b])-point(v[a]),point(v[c])-point(v[a])));
        for (auto j:{a,b,c}) {
            v[j].normal[0]+=float(n.x);
            v[j].normal[1]+=float(n.y);
            v[j].normal[2]+=float(n.z);
        }
        kit.indices.insert(kit.indices.end(),{a,b,c});
    }
    void connect(Index a,Index b,int sides) {
        for (int j=0;j<sides;++j) {
            int k=(j+1)%sides;
            triangle(a+j,a+k,b+k);
            triangle(a+j,b+k,b+j);
        }
    }
    // A meridian loft from pole to pole. The profile may twist, taper or
    // bulge along its length. Both tips close at a single vertex.
    template <class F>
    void loft(int sides,int rings,F make) {
        Index first=make(0.,0.);
        for (int i=1;i<rings;++i) {
            for (int j=0;j<sides;++j) make(double(i)/rings,tau*j/sides);
            if (i>1) connect(first+1+(i-2)*sides,first+1+(i-1)*sides,sides);
        }
        auto last=make(1.,0.);
        for (int j=0;j<sides;++j) {
            int k=(j+1)%sides;
            triangle(first,first+1+k,first+1+j);
            triangle(last,last-sides+j,last-sides+k);
        }
    }
    void cushion(V3 center,V3 extent,RGB color,double corner=1,int sides=16,double tilt=0) {
        const double c=std::cos(tilt), s=std::sin(tilt);
        loft(sides,std::max(6,sides/2),[&](double f,double a) {
            auto h=(f-.5)*tau/2;
            auto r=f==0 || f==1 ? 0. : soft(std::cos(h),corner);
            auto x=extent.x*r*soft(std::cos(a),corner);
            auto y=extent.y*r*soft(std::sin(a),corner);
            auto z=extent.z*soft(std::sin(h),corner);
            return vertex(center+V3{c*x+s*z,y,c*z-s*x},
                          h<0 ? shadowed(color,-.095*std::sin(h)) : lit(color,.082*std::sin(h)));
        });
    }
    void bead(V3 center,double radius,RGB color) {
        cushion(center,{radius,radius,radius},color,1,10);
    }
    template<class F>
    void cord(RGB color,double thickness,int steps,F path,bool closed=false,int sides=8) {
        auto start=Index(kit.vertices.size());
        auto first=closed ? start : vertex(path(0.),color);
        V3 up{0,-1,0};
        for (int i=0;i<=steps-int(closed);++i) {
            double t=double(i)/steps;
            auto tangent=unit(path(closed ? t+.0001 : std::min(1.,t+.0001))-
                              path(closed ? t-.0001 : std::max(0.,t-.0001)));
            if (std::abs(dot(tangent,up))>.99)
                up=std::abs(tangent.z)<.95 ? V3{0,0,1} : V3{1,0,0};
            auto across=unit(cross(up,tangent));
            up=cross(tangent,across);
            auto section=Index(kit.vertices.size());
            for (int j=0;j<sides;++j) {
                double a=tau*j/sides;
                vertex(path(t)+(across*std::cos(a)+up*std::sin(a))*thickness,color);
            }
            if (i) connect(section-sides,section,sides);
        }
        if (closed) {
            connect(first+(steps-1)*sides,first,sides);
        } else {
            auto end=vertex(path(1.),color);
            for (int j=0;j<sides;++j) {
                int k=(j+1)%sides;
                triangle(first,first+k+1,first+j+1);
                triangle(end,end-sides+j,end-sides+k);
            }
        }
    }

    // A six-panel cap with a bound visor, a short welt and a fabric button.
    void cap(RGB color) {
        const RGB rim=shadowed(color,.34), seam=lit(color,.17);
        const auto dome=[](double t,double a) {
            double s=std::sin(t), c=std::cos(t);
            double w=1-.024*std::cos(6*a)*c;
            return V3{.38*std::sin(a)*c*w, -.342*std::cos(a)*c*w+.037*s,.039+.297*s};
        };
        loft(36,12,[&](double f,double a) {
            return vertex(dome((f-.5)*tau/2,a), f<.5 ? rim : color);
        });
        cushion({0,0,.033},{.384,.355,.056},rim,.54,32);
        // A gently rolled edge across the brow. The bill curves down at
        // both temples, so the seam remains visible from the side.
        loft(32,10,[&](double f,double a) {
            double t=(f-.5)*tau/2;
            double r=std::cos(t);
            double x=.45*r*std::cos(a), y=-.242+.282*r*std::sin(a);
            double z=.042+.095*y-.34*x*x+.034*soft(std::sin(t),.76);
            RGB tint=f<.44 ? shadowed(color,.42) : f<.57 ? seam : color;
            return vertex({x,y,z},tint);
        });
        cord(seam,.008,32,[](double t){
            double a=t*tau*.5;
            double x=.408*std::cos(a), y=-.242-.254*std::sin(a);
            return V3{x,y,.058+.095*y-.34*x*x};
        });
        for (int j=0;j<6;++j) {
            double a=(j+.5)*tau/6;
            cord(seam,.006,10,[&](double t) { return dome(.14+1.39*t,a)*1.004; },false,6);
        }
        cushion({0,.036,.336},{.057,.057,.028},rim,.85,16);
        for (double sign:{-1.,1.}) {
            auto stud=dome(.452,sign*1.508);
            bead(stud,.025,brass);
            bead(stud+unit(stud)*.013,.016,rim);
        }
    }

    // A soft panto frame with a high nose bridge, tiny brass hinges,
    // and temples tucked under the fur. Blink geometry is never a parent.
    void glasses(const Fit &fit,RGB color) {
        auto &l=fit.eyes[0], &r=fit.eyes[1];
        const double spread=(l.x()-r.x())*.5;
        V3 bridge[2];
        for (int i=0;i<2;++i) {
            auto &eye=fit.eyes[i];
            double side=i?-1.:1.;
            double rx=std::min(spread-.033,(eye.right-eye.left)*.5+.063);
            double rz=(eye.high-eye.low)*.5+.064;
            double cx=side*spread, cz=eye.z()-(l.z()+r.z())*.5;
            auto rim=[&](double t) {
                double a=t*tau;
                auto h=soft(std::sin(a),.91);
                auto u=soft(std::cos(a),.91)*(1+.107*h);
                return V3{cx+rx*u,.058*side*u,cz+rz*h};
            };
            cord(color,.024,40,rim,true,9);
            auto hinge=rim(i?.446:.054);
            auto stop=V3{side*std::min(.70,fit.width*.80),.643,.006};
            cord(shadowed(color,.22),.022,12,[&](double t) {
                auto u=1-t;
                return hinge*(u*u)+V3{side*std::min(.875,fit.width+.113),.167,.106}*(2*t*u)+stop*(t*t);
            });
            cushion(hinge,{.045,.030,.035},color,.62,12);
            bead(hinge+V3{0,-.027,0},.015,brass);
            bridge[i]=rim(i?.035:.465);
        }
        // Keep the bridge above the nose on the longer canine muzzles.
        double gap=std::abs(bridge[0].x-bridge[1].x);
        auto middle=(bridge[0]+bridge[1])*.5+V3{0,-.023,std::min(.096,gap*.5)};
        cord(color,std::min(.022,.25*gap),10,[&](double t) {
            auto u=1-t;
            return bridge[0]*(u*u)+middle*(2*t*u)+bridge[1]*(t*t);
        });
    }

    void satchel(RGB color) {
        RGB leather=0x8d4932, piping=shadowed(color,.35);
        // Lined pack with a folded flap, two pockets and a grab handle.
        cushion({0,0,.125},{.358,.246,.203},piping,.54,24);
        cushion({0,-.009,.159},{.344,.260,.193},color,.56,24);
        cushion({0,-.126,.27},{.351,.166,.103},lit(color,.105),.52,24);
        cushion({0,-.253,.138},{.250,.059,.109},piping,.52,20);
        cushion({0,-.263,.142},{.244,.059,.097},lit(color,.17),.51,20);
        cord(leather,.024,20,[](double t) {
            return V3{.118*std::cos(t*tau*.5),.109,.325+.121*std::sin(t*tau*.5)};
        });
        for (double s:{-1.,1.}) {
            cushion({s*.328,.018,.111},{.076,.150,.107},piping,.55,16);
            cushion({s*.34,.021,.175},{.073,.158,.060},lit(color,.15),.55,16);
            cord(leather,.028,22,[&](double t) {
                double a=.09+t*2.41;
                return V3{.198*s,-.077-.218*soft(std::cos(a),.48),
                          .192+.185*soft(std::sin(a),.48)};
            });
            cushion({s*.20,-.308,.221},{.043,.022,.104},leather,.48,14);
            cushion({s*.20,-.329,.237},{.056,.014,.042},brass,.48,12);
            cushion({s*.20,-.34,.24},{.032,.008,.020},caramel,.45,12);
            bead({s*.20,-.326,.162},.015,cream);
        }
    }

    // Follow the circumference of the fitted neckline. A separate rolled
    // edge at each side catches the light even on very dark coats.
    void collar(const Fit &fit,RGB color,double width,double offset) {
        struct Layer { double out, up; RGB ink; };
        const RGB dark=shadowed(color,.35), trim=lit(color,.36);
        Layer profile[]={{-.042,-.049,dark},{-.019,-.071,dark},{.020,-.077,dark},
                         {.047,-.069,trim},{.050,-.055,trim},{.043,-.047,color},
                         {.044,.039,color},{.050,.050,trim},{.048,.065,trim},
                         {.020,.077,dark},{-.019,.071,dark},{-.042,.049,dark}};
        auto first=Index(kit.vertices.size());
        for (int j=0;j<samples;++j) {
            auto &slot=fit.neck[j];
            double a=tau*j/samples;
            auto r=slot.radius*.64+
                (fit.neck[(j+samples-1)%samples].radius+fit.neck[(j+1)%samples].radius)*.18;
            V3 out{std::sin(a),-std::cos(a)*Fit::c,-std::cos(a)*Fit::s};
            V3 up{0,-Fit::s,Fit::c};
            for (auto &v:profile)
                vertex(Fit::center+out*(r+v.out+offset)+up*(v.up*width),v.ink,slot.skin);
        }
        // Profile goes counterclockwise in the (out,up) plane, while the
        // circumference starts at the front and goes towards +X.
        constexpr int count=int(std::size(profile));
        for (int i=0;i<samples;++i)
            connect(first+((i+1)%samples)*count,first+i*count,count);
    }

    // Champlevé-style emblems. A beveled gilded lip surrounds the
    // enamel center. Control points deliberately round each raised tip.
    void badge(int shape,RGB color) {
        auto outline=[&](double a) {
            if (shape==SCWearStar) {
                auto r=.838+.206*std::cos(5*a)+.043*std::cos(10*a)-.013*std::cos(15*a);
                return V3{-.138*r*std::sin(a),0,.138*r*std::cos(a)};
            }
            if (shape==SCWearHeart) {
                auto x=std::sin(a);
                auto h=(13*std::cos(a)-5*std::cos(2*a)-2*std::cos(3*a)-std::cos(4*a))/16;
                return V3{-.132*x*(.105+.895*x*x),0,.134*(h+.123)};
            }
            return V3{-.123*std::sin(a),0,.123*std::cos(a)};
        };
        struct Enamel { double extent, depth; RGB tone; };
        const Enamel shapeRows[]={{0,-.034,caramel},{.82,-.034,caramel},{.974,-.025,caramel},
            {1,-.013,brass},{1,.013,brass},{.956,.029,cream},{.845,.032,brass},
            {.812,.030,shadowed(color,.22)},{.721,.042,color},{.38,.053,lit(color,.09)},
            {0,.056,lit(color,.13)}};
        constexpr int steps=int(std::size(shapeRows))-1;
        loft(shape==SCWearStar?50:shape==SCWearHeart?44:32,steps,[&](double t,double a){
            const auto &row=shapeRows[int(std::round(steps*t))];
            return vertex(outline(a)*row.extent+V3{0,-row.depth,0},row.tone);
        });
        cushion({-.036,-.050,.047},{.020,.006,.010},lit(color,.75),1,10,-.58);
    }
    void silk(RGB color) {
        for (double s:{-1.,1.}) {
            cushion({s*.076,.026,-.065},{.053,.022,.118},shadowed(color),.49,14,s*.51);
            // A gathered waist flowing into a full bow loop.
            loft(16,12,[&](double t,double a) {
                double u=std::sin((t-.5)*tau*.5);
                double r=std::sqrt(std::max(0.,1-u*u));
                double gather=1.+.16*std::cos(4*a)*(1-u)*.5;
                return vertex({s*(.123+.142*u),.014+.053*std::cos(a)*r*gather,
                               .017*u+s*(.109+.053*u)*std::sin(a)*r},
                              std::cos(a)<0 ? color : shadowed(color,.22));
            });
        }
        cushion({0,-.028,-.002},{.064,.061,.077},lit(color,.17),.69,16);
    }
    void detail(int shape,RGB color) {
        switch (shape) {
            case SCWearBow: silk(color); break;
            case SCWearBead:
                cushion({},{.068,.060,.068},color,1,16);
                bead({-.016,-.05,.03},.014,lit(color,.84));
                break;
            case SCWearBand: case SCWearPanel: {
                double x=shape==SCWearBand?.246:.172, z=shape==SCWearBand?.048:.104;
                cushion({},{x,.036,z},shadowed(color,.31),.45,20);
                cushion({0,-.013,0},{x-.012,.037,z-.012},color,.46,20);
                break;
            }
            default: badge(shape,color); break;
        }
    }
};

struct Mount {
    Frame center;
    V3 pin;
    double across, up, surface, size;
    uint8_t joint;
};

// Only an ornament rotates freely on the collar. Its woven strap must
// continue to enclose the neck even when the user turns the clasp over.
Mount base(SCWearKit &kit,const Fit &fit,SCWearPart p,bool present) {
    const double x=p.x*.01, y=p.y*.01, d=p.depth*.01, scale=p.size*.01;
    const double tilt=p.tilt*tau/360.;
    double w=std::clamp(fit.width/.665,.92,1.08);
    if (p.mount==SCWearHat) {
        Frame f{{x*.17,-.802-d*.096,fit.crown-.073+y*.088},scale*w,tilt,.095};
        if (present) Sculpt{kit,f,5}.cap(p.color);
        return {f,{0,-.315,.164},.302,.139,.113,.79,5};
    }
    if (p.mount==SCWearGlasses) {
        auto &l=fit.eyes[0], &r=fit.eyes[1];
        V3 mid{(l.x()+r.x())*.5+x*.105,std::min(l.front,r.front)-.074-d*.061,
               (l.z()+r.z())*.5+.019+y*.119};
        Frame f{mid,scale,tilt};
        if (present) Sculpt{kit,f,5}.glasses(fit,p.color);
        return {f,{0,-.091,.084},.492,.190,.07,.48,5};
    }
    if (p.mount==SCWearBackpack) {
        Frame f{{-.144*x,.193+.112*d,fit.back-.056+y*.081},scale,tilt,0,-1};
        if (present) Sculpt{kit,f,2}.satchel(p.color);
        return {f,{0,-.337,.18},.294,.137,.086,.72,2};
    }
    Frame band{{0,0,.058*y}};
    double out=.021*d;
    if (present) Sculpt{kit,band,3}.collar(fit,p.color,scale,out);
    auto neck=Fit::center+V3{0,-Fit::c,-Fit::s}*(fit.neck[0].radius+out);
    V3 clasp=neck+V3{.162*x,.032*x*x-.052,.058*y};
    Frame f{clasp,scale,tilt};
    if (present) {
        Sculpt hardware{kit,f,3};
        hardware.cushion({},{.066,.036,.071},shadowed(p.color),.52,16);
        hardware.cord(brass,.012,24,[](double t) {
            return V3{.045*std::cos(t*tau),-.026,-.051+.052*std::sin(t*tau)};
        },true);
        hardware.bead({0,-.036,.014},.024,brass);
    }
    return {f,{0,-.031,-.151},.32,.169,.125,.962,3};
}

// Separate stacked badges only where their centers overlap. Preserve an
// explicit depth edit, and let a smaller piece sit on the face of a taller
// piece beneath it. Distant buttons don't float farther out as more are added.
struct Layers {
    struct Spot { double x, z, half, relief, lift; };
    std::array<Spot,SCWearLimit> spots{};
    int count=0;
    double add(V3 center,int shape,double size) {
        const double half=(shape==SCWearBead ? .065 : .125)*size;
        const double relief=(shape==SCWearBow ? .089 : shape==SCWearBead ? .061 :
                             shape==SCWearBand || shape==SCWearPanel ? .050 : .056)*size;
        double lift=0.;
        for (int j=0;j<count;++j) {
            const auto &p=spots[j];
            if (std::hypot(center.x-p.x,center.z-p.z)<.85*(half+p.half))
                lift=std::max(lift,p.lift+.008+p.relief-relief);
        }
        spots[count++]={center.x,center.z,half,relief,lift};
        return lift;
    }
};

void ornament(SCWearKit &kit,const Mount &at,SCWearPart p,Layers &layers,
              const Fit &fit,const SCMesh &mesh,const SCVertex *v,bool basePresent) {
    double x=p.x*.01, y=p.y*.01;
    const double size=at.size*p.size*.01;
    auto offset=at.pin+V3{at.across*x,at.surface*x*x,at.up*y};
    if (p.mount==SCWearCollar && (p.shape==SCWearBow || p.shape==SCWearBand))
        offset.z+=.117;
    const auto depth=.00091*p.depth+layers.add(offset,p.shape,size);
    offset.y-=depth;
    const SCVertex *fastener=nullptr;
    Frame f=at.center;
    f.origin=at.center.place(offset);
    // A supporting shape can be switched out at any time. A bare pin
    // keeps its local edit and finds the coat with the same semantic mount.
    if (!basePresent) {
        double px=at.across*x, h=0;
        f.pitch=0;
        switch (p.mount) {
            case SCWearHat: h=fit.crown-.171+.091*y-.098*x*x; f.pitch=-.50; break;
            case SCWearGlasses: h=(fit.eyes[0].z()+fit.eyes[1].z())*.5+.114+.12*y; break;
            case SCWearBackpack: px=-px; h=.318-.185*y; f.pitch=-1.34; break;
            default: h=.776+.174*y; break;
        }
        f.origin=fit.pin(mesh,v,p.mount,px,h,fastener);
        if (at.joint==5) fastener=nullptr;
        f.origin=f.place({0,-.014-depth,0});
    }
    f.roll+=p.tilt*tau/360.;
    f.scale*=size;
    Sculpt{kit,f,at.joint,fastener}.detail(p.shape,p.color);
}

bool valid(const SCWearPart &p) {
    return p.mount>=SCWearHat && p.mount<=SCWearBackpack && p.shape>=SCWearBase && p.shape<=SCWearBand &&
           p.color>=0 && p.color<=0xffffff && p.x>=-100 && p.x<=100 && p.y>=-100 && p.y<=100 &&
           p.depth>=-100 && p.depth<=100 && p.size>=50 && p.size<=160 && p.tilt>=-180 && p.tilt<=180;
}
} // namespace

#include "StudioDecal.inc"

SCWearKit *sc_wear_make(const SCModel *model,const SCWearPart *parts,int32_t partCount,
                        const SCVertex *fitted,int32_t count,SCMemeMesh *out) {
    return sc_detail_wear(model,parts,partCount,fitted,count,{},nullptr,0,out);
}
SCWearKit *sc_detail_wear(const SCModel *model,const SCWearPart *parts,int32_t partCount,
                          const SCVertex *fitted,int32_t count,SCStudioDetail detail,
                          const SCDecal *decals,int32_t decalCount,SCMemeMesh *out) {
    if (!out) return nullptr;
    *out={};
    if (!sc_detail_valid(detail,decals,decalCount) || !model || !parts || partCount<1 || partCount>SCWearLimit || !fitted ||
        count<1 || count!=model->mesh.vertexCount) return nullptr;
    const SCWearPart *bases[5]{};
    bool active[5]{};
    for (int i=0;i<partCount;++i) {
        const auto &p=parts[i];
        if (!valid(p)) return nullptr;
        active[p.mount]=true;
        if (p.shape!=SCWearBase) continue;
        if (bases[p.mount]) return nullptr;
        bases[p.mount]=&p;
    }
    Fit fit;
    if (!fit.take(*model,fitted)) return nullptr;
    auto kit=std::make_unique<SCWearKit>();
    for (int k=SCWearHat;k<=SCWearBackpack;++k) {
        if (!active[k]) continue;
        auto &panel=kit->panel[k];
        panel.start=uint32_t(kit->indices.size());
        auto first=kit->vertices.size();
        auto mount=base(*kit,fit,bases[k] ? *bases[k] : SCWearPart{k,0,0,0,0,0,100,0},bases[k]!=nullptr);
        // The woven collar stays on the neck. Its dangling ornaments swing.
        if (k==SCWearCollar) first=kit->vertices.size();
        Layers layers;
        for (int i=0;i<partCount;++i) {
            if (parts[i].mount==k && parts[i].shape!=SCWearBase)
                ornament(*kit,mount,parts[i],layers,fit,model->mesh,fitted,bases[k]!=nullptr);
        }
        panel.end=uint32_t(kit->indices.size());
        panel.side=k==SCWearBackpack?-1.:1.;
        panelBounds(panel,*kit);
        if (detail.bounce) {
            for (size_t index=first;index<kit->vertices.size();++index) {
                auto &v=kit->vertices[index];
                if (v.weights[0]==255 && v.bones[0]==mount.joint) v.bones[0]=uint8_t(54+k);
            }
        }
    }
    if (kit->vertices.empty() || kit->indices.empty()) return nullptr;
    for (auto &v:kit->vertices) {
        V3 n{v.normal[0],v.normal[1],v.normal[2]};
        if (length(n)<1.e-8) return nullptr;
        n=unit(n);
        v.normal[0]=float(n.x);
        v.normal[1]=float(n.y);
        v.normal[2]=float(n.z);
    }
    if (!addDecals(*kit,decals,decalCount)) return nullptr;
    out->fit.crown=float(fit.crown);
    out->fit.width=float(fit.width);
    out->fit.tipY=float(fit.face);
    out->fit.back=float(fit.back);
    out->vertices=kit->vertices.data();
    out->indices=kit->indices.data();
    out->vertexCount=int32_t(kit->vertices.size());
    out->indexCount=int32_t(kit->indices.size());
    return kit.release();
}

void sc_wear_free(SCWearKit *kit) { delete kit; }
