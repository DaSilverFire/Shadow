// Keepsake pieces for the 2027 wardrobe. Local coordinates face -Y, with Z up.
// The classic trim and these extra vertices share a single draw and dye palette.
#include "ShadowCore.h"
#include "Pose.hpp"
#include <algorithm>
#include <memory>
#include <vector>

struct SCGala {
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices;
};

namespace {
using shadow::V3;
using shadow::cross;
using shadow::length;
constexpr double tau = 6.283185307179586;
enum Ink { fabric, gold, hat, brim, milk, red, cloth, hem, highlight,
           dark, leaf, wheat, rose, sky, lilac, orange, frame, hinge, shine,
           lens, bag, seam, light, navy, cocoa, white };
V3 unit(V3 p) { return p * (1. / std::max(1.e-12, length(p))); }
V3 radial(double a) { return {std::cos(a), 0, std::sin(a)}; }
V3 flat(double a) { return {std::cos(a), std::sin(a), 0}; }

struct Fit {
    double crown=0, left=2, right=0, front=0, low=3, high=0, chest=0, saddle=0;
    double width=0, rump=0, bib=0;
    uint8_t neck=3, spine=2, shoulder=3;
    double distance=10;
    V3 clasp{};
    bool lowHead() const { return crown < 1.82; }

    // Sample attachment points on the visible pet. In particular, the flat
    // amphibian head and the high turtle shell need independent measurements.
    bool read(const SCMesh &m) {
        if (!m.parts || !m.vertices || !m.indices || !m.paints ||
            m.partCount<3 || m.indexCount<=0 || m.vertexCount<=0 || m.paintCount<=0) return false;
        for (int i=0;i<m.partCount;i++) {
            const auto &part=m.parts[i];
            if (part.paint>=uint32_t(m.paintCount) || part.first>uint32_t(m.indexCount) ||
                part.count>uint32_t(m.indexCount)-part.first) return false;
            auto &paint=m.paints[part.paint];
            const bool eye=paint.kind==SCPaintByMap && paint.picture==1;
            if (i!=0 && i!=2 && !eye) continue;
            for (unsigned j=0;j<part.count;j++) {
                auto k=m.indices[part.first+j];
                if (k>=uint32_t(m.vertexCount)) return false;
                auto &v=m.vertices[k];
                const double x=v.position[0], y=v.position[1], z=v.position[2];
                if (eye && v.bones[0]==8 && x>0) {
                    left=std::min(x,left); right=std::max(x,right); front=std::min(y,front);
                    low=std::min(z,low); high=std::max(z,high);
                }
                if (i==2 && v.bones[0]==5 && std::abs(x)<.098 && std::abs(y+.71)<.118)
                    crown=std::max(crown,z);
                if (i!=0) continue;
                // On short-necked pets the jaw rests directly on the chest.
                // Select the visible fastener on the side of the collar.
                if (x>.22 && y>-.55 && y<.015 && z>.74 && v.bones[0]<5) {
                    double cut=z-.774-.73*(y+.93)-.17*x*x;
                    const double error=std::abs(cut)+.35*std::abs(y+.28)-.64*x;
                    if (error<distance) {
                        distance=error; clasp={x,y,z}; shoulder=v.bones[0];
                    }
                }
                if (std::abs(x)<.045 && std::abs(z-.78)<.033 && y<chest) {
                    chest=y; neck=v.bones[0];
                }
                if (std::abs(x)<.06 && std::abs(y-.157)<.064 && z>saddle) {
                    saddle=z; spine=v.bones[0];
                }
                if (y>.18 && y<.78 && z>.6) {
                    width=std::max(width,x); rump=std::max(rump,z);
                }
            }
        }
        bib=std::clamp(.774+.73*(chest+.93),.57,.89);
        return crown>1.55 && crown<2.65 && front<-.9 && front>-2 && left<right && right<.9 &&
               chest<-.5 && chest>-1.6 && saddle>.9 && saddle<2.2 && spine<43 && neck<43;
    }
};

struct Maker {
    SCGala &out;
    Fit fit;
    uint8_t bone=5;
    V3 origin{};
    double size=1;
    float flutter=0;
    double swivel=0;

    void vertex(Ink ink, V3 p, V3 n) {
        if (swivel!=0) {
            double s=std::sin(swivel), c=std::cos(swivel);
            p={c*p.x-s*p.y,s*p.x+c*p.y,p.z};
            n={c*n.x-s*n.y,s*n.x+c*n.y,n.z};
        }
        p=origin+p*size;
        out.vertices.push_back({{float(p.x),float(p.y),float(p.z)}, {float(n.x),float(n.y),float(n.z)},
                                {float(ink),flutter},{bone,0,0,0},{255,0,0,0}});
    }
    void quad(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
        out.indices.insert(out.indices.end(),{a,b,c,b,d,c});
    }
    // Rounded closed shapes with a single vertex at each pole.
    void oval(Ink ink,V3 p,V3 r,double tilt=0,int count=14) {
        const int rows=std::max(5,count/2);
        const double c=std::cos(tilt),s=std::sin(tilt);
        auto turn=[&](V3 v){return V3{v.x*c+v.z*s,v.y,v.z*c-v.x*s};};
        uint32_t base=uint32_t(out.vertices.size());
        vertex(ink,p+turn({0,0,-r.z}),turn({0,0,-1}));
        for (int j=1;j<rows;j++) {
            double a=tau*(double(j)/rows-.5)*.5;
            for (int i=0;i<count;i++) {
                V3 w=flat(tau*i/count)*std::cos(a); w.z=std::sin(a);
                vertex(ink,p+turn({w.x*r.x,w.y*r.y,w.z*r.z}),turn(unit({w.x/r.x,w.y/r.y,w.z/r.z})));
            }
        }
        uint32_t top=uint32_t(out.vertices.size());
        vertex(ink,p+turn({0,0,r.z}),turn({0,0,1}));
        for (int i=0;i<count;i++) {
            auto a=base+1+i,b=base+1+(i+1)%count;
            out.indices.insert(out.indices.end(),{base,b,a});
            for (int j=1;j<rows-1;j++) {
                quad(a,b,a+count,b+count); a+=count; b+=count;
            }
            out.indices.insert(out.indices.end(),{a,b,top});
        }
    }
    void bead(Ink ink,V3 p,double r,int steps=10) { oval(ink,p,{r,r,r},0,steps); }

    // Sweep a tube in a plane, preserving round corners at the joins.
    template<class Path> void tube(Ink ink,int steps,Path point,V3 normal,double r,bool closed=true) {
        const uint32_t start=uint32_t(out.vertices.size());
        const int sides=8;
        for (int i=0;i<steps+(closed?0:1);i++) {
            const double t=double(i)/steps;
            V3 tangent=unit(point(t+.0001)-point(t-.0001));
            V3 across=unit(cross(normal,tangent)),up=cross(tangent,across);
            for (int j=0;j<sides;j++) {
                double a=tau*j/sides;
                auto n=across*std::cos(a)+up*std::sin(a);
                vertex(ink,point(t)+n*r,n);
                if (i<steps) {
                    unsigned k=start+i*sides,h=start+((i+1)%steps)*sides;
                    if (!closed) h=k+sides;
                    int next=(j+1)%sides;
                    quad(k+j,k+next,h+j,h+next);
                }
            }
        }
    }
    // Tapered stem, axis from bottom to top. Both ends are capped.
    void stem(Ink ink,V3 p,V3 q,double r,double end=-1,int steps=9) {
        if (end<0) end=r;
        V3 direction=unit(q-p),x=unit(cross(direction,std::abs(direction.z)<.93?V3{0,0,1}:V3{0,1,0}));
        V3 y=cross(direction,x);
        uint32_t base=uint32_t(out.vertices.size());
        double slope=(r-end)/std::max(.0001,length(q-p));
        for(int i=0;i<steps;i++) {
            V3 d=x*std::cos(tau*i/steps)+y*std::sin(tau*i/steps);
            V3 n=unit(d+direction*slope);
            vertex(ink,p+d*r,n); vertex(ink,q+d*end,n);
            vertex(ink,p+d*r,direction*(-1)); vertex(ink,q+d*end,direction);
        }
        for(int i=0;i<steps;i++) {
            unsigned a=base+4*i,b=base+4*((i+1)%steps);
            quad(a,b,a+1,b+1);
            if(i>0 && i+1<steps) out.indices.insert(out.indices.end(),{base+2,b+2,a+2,base+3,a+3,b+3});
        }
    }
    void star(Ink ink,V3 at,double r,int points=5,double rotation=0) {
        uint32_t base=uint32_t(out.vertices.size());
        vertex(ink,at+V3{0,-.32*r,0},{0,-1,0});
        vertex(ink,at+V3{0,.32*r,0},{0,1,0});
        for (int i=0;i<2*points;i++) {
            auto d=radial(tau*(.25+double(i)/(points*2))+rotation);
            vertex(ink,at+d*(r*(i%2==0?1:.48)),d);
            unsigned a=base+2+i,b=base+2+(i+1)%(2*points);
            out.indices.insert(out.indices.end(),{base,a,b,base+1,b,a});
        }
    }

    void burst(V3 center,double radius,Ink accent) {
        for (int i=0;i<10;i++) {
            double a=tau*i/10;
            auto d=radial(a);
            V3 tip=center+d*(radius*(i%2 ? .8:1.));
            const Ink color=i%2 ? accent:gold;
            stem(color,center+d*(.18*radius),tip,radius*.078,radius*.039,7);
            bead(i%2 ? milk:accent,tip,.115*radius,8);
        }
        star(accent,center+V3{0,-.023,0},.625*radius);
        bead(white,center+V3{0,-.052,0},radius*.17);
    }

    void head(bool band) {
        bone=5;
        origin={0,-.815,fit.crown-.048};
        size=std::clamp((fit.crown-1.2)*1.28,.83,1.);
        const bool low=fit.lowHead();
        if (low) {
            origin.y=-.94;
            origin.z=fit.crown+(band?.041:-.005);
            size=band?1.:.87;
        }
        if (band) {
            // A velvet horseshoe drops round the ears. Bright wire sparklers
            // fan out past the ears, each on its own enamel socket.
            auto bow=[low](double t) {
                double a=(t-.5)*2.68;
                return V3{(low?.709:.578)*std::sin(a),-.148-.064*std::sin(a)*std::sin(a),
                          .049-(low?.245:.39)*(1-std::cos(a))};
            };
            tube(hat,40,bow,{0,-1,0},.062,false);
            for(int side:{-1,1}) {
                bead(brim,bow(side<0?0.:1.),.064);
                V3 root=bow(.5+.184*side), tip={side*(low?.576:.536),-.245,low?.48:.309};
                stem(gold,root,tip,.022,.014);
                oval(hat,root,{.082,.07,.087});
                bead(milk,root+V3{0,-.059,.005},.036);
                burst(tip,.179,side<0 ? rose:sky);
            }
            star(gold,{0,-.217,.062},.089);
            return;
        }
        stem(brim,{0,0,.004},{0,0,.149},.326,.352,40);
        for(int row:{0,1}) {
            tube(hat,40,[&](double t){return flat(t*tau)*(.325+.024*row)+V3{0,0,.042+.106*row};},
                 {0,0,1},.032);
        }
        for(int i=0;i<8;i++) {
            double a=tau*i/8.-tau*.25;
            V3 d=flat(a);
            auto top=d*.38+V3{0,0,.268+(i%2==0?.045:0.)};
            for (int side:{-1,1})
                stem(hat,flat(a+side*.3927)*.344+V3{0,0,.143},top,.026,.036);
            bead(i%2?sky:rose,top,.041);
            bead(i%2?highlight:milk,d*.345+V3{0,0,.098},.033);
        }
        burst({0,-.384,.366},.178,hat);
    }

    void glasses(bool canine) {
        // Two open frames preserve the original blink. The four digits sit on
        // the top rail so the cut-outs never land across a pupil.
        const double spread=(fit.left+fit.right)*.5;
        double rx=std::min(spread-.043,(fit.right-fit.left)*.5+.065);
        double rz=std::clamp((fit.high-fit.low)*.5+.028,.146,.18);
        bone=5; size=1;
        origin={0,fit.front-.071,(fit.low+fit.high)*.5+(canine?.024:0.)};
        for (int side:{-1,1}) {
            tube(frame,40,[&](double t) {
                auto d=radial(t*tau);
                return V3{side*spread+rx*d.x,.035*side*d.x,rz*d.z-.009};
            },{0,-1,0},.027);
            auto at=V3{side*(spread+rx),.035,-.009};
            stem(hinge,at,at+V3{side*.10,.462,-.022},.026);
            star(milk,at+V3{0,-.024,0},.053,4);
            stem(frame,{side*(spread-rx),-.035,.023},{0,-.098,.102},.023);
        }
        bead(shine,{0,-.098,.102},.026);
        const double advance=std::clamp(spread*.82,.226,.264);
        const double height=.234, width=advance*.67;
        auto rail=[&](double t){return V3{(t-.5)*advance*4.17,-.051,rz-.002};};
        tube(hinge,12,rail,{0,-1,0},.025,false);
        for (int side:{-1,1}) {
            stem(hinge,{side*spread,0,rz-.012},{side*spread,-.05,rz},.029);
            bead(shine,rail(side<0?0:1),.034);
        }
        // Paths run from the upper edge of each digit down to its baseline.
        const char *letters[]={"01103041420444","011030414334140301","01103041420444","004014"};
        for (int i=0;i<4;i++) {
            const char *path=letters[i];
            V3 prev{};
            for (int k=0;path[k];k+=2) {
                const double x=(i-1.5)*advance+width*((path[k]-'0')*.25-.5);
                V3 v{x,-.064,rz+.015+height*(1.-.25*(path[k+1]-'0'))};
                if (k) stem(frame,prev,v,.028);
                bead(frame,v,.028,10);
                prev=v;
            }
        }
    }

    void pendant(bool clock) {
        bone=fit.neck; origin={0,fit.chest-.075,fit.bib}; size=1;
        if (fit.lowHead() && fit.distance<5) {
            bone=fit.shoulder;
            swivel=1.18;
            size=.91;
            origin=fit.clasp+V3{.046,-.028,.013};
        }
        // On the two very wide, low faces, the upper arm covers the
        // center of the clasp. Wrap the loop over the shoulder seam.
        if (fit.lowHead() && fit.saddle<1.5 && fit.distance<5) {
            origin=fit.clasp;
            swivel=0;
            size=1;
            const V3 end{.204,.149,.128};
            stem(clock?gold:dark,{-.018,0,-.042},end,.022);
            swivel=1.38;
            origin=origin+end;
            size=.93;
        }
        if (!clock) {
            oval(dark,{0,.046,0},{.09,.134,.061});
            for (int s:{-1,1}) {
                oval(dark,{.103*s,-.022,.004},{.112,.063,.075},-.24*s);
                oval(hem,{.147*s,-.035,.012},{.021,.054,.073},-.24*s);
            }
            bead(cloth,{0,-.071,0},.064);
            swivel=0;
            return;
        }
        // A pocket watch. Its short hand stops one tick before midnight.
        V3 p{0,-.013,-.158};
        // Wrap the bail over the fabric, so the watch remains attached in profile.
        stem(gold,{0,.14,.04},{0,-.012,.031},.029);
        for (int side:{-1,1})
            stem(gold,{side*.14,.124,.039},{0,-.013,.01},.016);
        tube(gold,18,[&](double t){return p+radial(t*tau)*.045+V3{0,0,.157};},{0,-1,0},.014);
        stem(wheat,p+V3{0,0,.112},p+V3{0,0,.157},.038);
        oval(gold,p,{.15,.057,.15},0,28);
        stem(dark,p+V3{0,-.046,0},p+V3{0,-.063,0},.122,.12,36);
        tube(gold,36,[&](double t){return p+radial(t*tau)*.128+V3{0,-.052,0};},{0,-1,0},.014);
        for(int i=0;i<12;i++) {
            V3 d=radial(tau*i/12.);
            bead(i%3?gold:milk,p+d*.099+V3{0,-.066,0},i%3?.007:.012,8);
        }
        auto pin=p+V3{0,-.078,0};
        stem(milk,pin,pin+V3{0,0,.086},.010);
        stem(milk,pin,pin+V3{-.052,0,.043},.011);
        bead(gold,pin+V3{0,-.011,0},.018);
        swivel=0;
    }

    void pack() {
        bone=fit.spine; origin={0,.223,fit.saddle-.066};
        size=std::clamp(1.-(fit.saddle-1.4)*.68,.63,1.);
        if (fit.saddle>1.78) {
            // A high shell needs a wider pack with the launch tubes fanned
            // out across the top rather than buried in the curve of the shell.
            origin.z+=.042;
            size=.78;
        }
        oval(seam,{0,.045,.094},{.358,.318,.151},0,24);
        oval(bag,{0,.112,.174},{.326,.291,.152},0,22);
        for (int i:{-1,0,1}) {
            V3 axis=unit({i*.48,-.40,1}),center={.232*i,.139,.171};
            const double k=i==0?1.:.72;
            auto at=[&](double t) {return center+axis*(t*k);};
            // Paper firework tubes with candy-striped wrappers and pointed caps.
            stem(bag,at(-.075),at(.354),.115*k,.115*k,22);
            for (int band=0;band<3;band++)
                stem(band==1?milk:gold,at(.06+.094*band),at(.091+.094*band),.118*k,.118*k,22);
            stem(seam,at(.322),at(.363),.161*k,.161*k,24);
            stem(i==0 ? bag:gold,at(.363),at(.583),.158*k,.021*k,24);
            bead(milk,at(.583),.027*k);
        }
        for (int side:{-1,1}) {
            stem(gold,{side*.22,.22,.159},{side*.218,.286,.037},.028);
            oval(light,{side*.287,.068,.105},{.119,.177,.10});
        }
        star(milk,{0,.396,.187},.126);
        bead(gold,{0,.424,.187},.05);
    }

    void cape() {
        // A fitted, pleated mantle. The central notch leaves space for the
        // tail. Its edging, sequins and cloth carry the same flutter weight.
        bone=fit.spine;
        const double span=std::clamp(fit.width+.084,.63,.928)+(fit.saddle>1.78?.075:0.);
        const double high=std::max(fit.saddle,fit.rump);
        auto fold=[&](double u,double t) {
            const double x=u*(.39+t*(span-.39)+.077*std::sin(t*tau*.5));
            const double y=-.113+t*(.84+.163*std::abs(u)-.048*std::cos(4*tau*u));
            const double pleat=.048*std::cos(3*tau*u)*t;
            const double ridge=.075+.15*std::sin(t*tau*.5)+t*(high-fit.saddle+.057);
            const double side=(.17+.39*t)*u*u;
            return V3{x,y,ridge-side+pleat};
        };
        origin={0,0,fit.saddle};
        const int n=64,rows=24;
        for (int face:{1,-1}) {
            unsigned base=uint32_t(out.vertices.size());
            for (int j=0;j<=rows;j++) {
                double t=double(j)/rows;
                flutter=float(-2-t);
                for (int i=0;i<=n;i++) {
                    double u=2.*i/n-1.;
                    auto dx=fold(u+.001,t)-fold(u-.001,t);
                    auto dy=fold(u,t+.001)-fold(u,t-.001);
                    V3 normal=unit(cross(dx,dy));
                    vertex(face>0?bag:seam,fold(u,t)+normal*(face*.009),normal*face);
                    unsigned a=base+j*(n+1)+i;
                    if (i<n && j<rows) {
                        if (face>0) quad(a,a+1,a+n+1,a+n+2);
                        else quad(a,a+n+1,a+1,a+n+2);
                    }
                }
            }
        }
        auto pipe=[&](double u1,double t1,double u2,double t2,double r) {
            const size_t a=out.vertices.size();
            stem(gold,fold(u1,t1),fold(u2,t2),r,r,7);
            for(size_t i=a;i<out.vertices.size();i++)
                out.vertices[i].uv[1]=float(-2-((i-a)%2?t2:t1));
        };
        for (int j=0;j<rows;j++) for(int s:{-1,1})
            pipe(s,double(j)/rows,s,double(j+1)/rows,.019);
        for (int i=0;i<n;i++) for(int t:{0,1}) {
            double a=2.*i/n-1.;
            pipe(a,t,a+2./n,t,t==0?.031:.023);
        }
        // Small enamel lozenges overlap the surface without emerging on
        // the lining. Their tangents follow the pleats, even at the sides.
        const Ink palette[]={milk,rose,sky,gold,light};
        for (int j=0;j<4;j++) for (int i=0;i<9;i++) {
            const double u=-.84+.206*i+.046*std::sin(i*11+j*3);
            const double t=.197+.222*j+.053*std::cos(i*5-j);
            flutter=float(-2-t);
            auto tangent=unit(fold(u+.001,t)-fold(u-.001,t));
            auto norm=unit(cross(tangent,fold(u,t+.001)-fold(u,t-.001)));
            V3 d=unit(tangent*std::cos(i+2*j)+cross(norm,tangent)*std::sin(i+2*j));
            V3 p=fold(u,t)+norm*.025;
            auto ink=palette[(i+3*j)%5];
            stem(ink,p-d*.027,p+d*.027,.019,.019,8);
        }
        flutter=0;
    }
};
} // namespace

SCGala *sc_gala_make(const SCMesh *m,int32_t canine,SCGalaItems items,SCMemeMesh *output) {
    if (!output) return nullptr;
    *output={};
    if (!m || (items.fireworks && items.sparkler) || (items.confetti && items.firework) ||
        (items.clock && items.tuxBow)) return nullptr;
    auto owner=std::make_unique<SCGala>();
    Maker draw{*owner,{}};
    if (!draw.fit.read(*m)) return nullptr;
    if (items.fireworks || items.sparkler) draw.head(items.sparkler);
    if (items.year) draw.glasses(canine);
    if (items.clock || items.tuxBow) draw.pendant(items.clock);
    if (items.firework) draw.pack();
    if (items.confetti) draw.cape();
    if (owner->vertices.empty()) return nullptr;
    output->vertices=owner->vertices.data(); output->indices=owner->indices.data();
    output->vertexCount=int32_t(owner->vertices.size()); output->indexCount=int32_t(owner->indices.size());
    return owner.release();
}

void sc_gala_free(SCGala *owner) { delete owner; }
