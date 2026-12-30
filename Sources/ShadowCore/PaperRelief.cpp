// A moving low relief for folded wallpaper. The host supplies the lighting,
// paper displacement and clipping. One local unit is one roaming pet size.
#include "ShadowCore.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int w=192,h=160;
constexpr float pitch=1.f/80;
constexpr int originX=96,originY=96;
struct XY {float x,y;};
XY operator+(XY a,XY b) {return {a.x+b.x,a.y+b.y};}
XY operator-(XY a,XY b) {return {a.x-b.x,a.y-b.y};}
XY operator*(XY a,float k) {return {a.x*k,a.y*k};}
float dot(XY a,XY b) {return a.x*b.x+a.y*b.y;}
float sat(float x) {return std::clamp(x,0.f,1.f);}
float square(float x) {return x*x;}
struct Skin {
    float level[h][w]{};

    // Smooth only the valley where two parts meet. Additive domes flatten
    // joined areas and turn the upper arms and thighs into bright knots.
    static void raise(float &v,float height,float q) {
        if (q>=1) return;
        float b=height*std::sqrt(1-q);
        float blend=std::max(.0f,.30f-std::abs(v-b));
        v=std::max(v,b)+std::min(std::min(v,b)*.16f,blend*blend*.49f);
    }
    template<class Fn> void draw(XY lo,XY hi,Fn fn) {
        int x0=std::max(0,int(lo.x*80+originX-.5f));
        int x1=std::min(w,int(hi.x*80+originX+.5f));
        int y0=std::max(0,int(lo.y*80+originY-.5f));
        int y1=std::min(h,int(hi.y*80+originY+.5f));
        for(int j=y0;j<y1;++j) for(int i=x0;i<x1;++i)
            fn(level[j][i],XY{(i-originX+.5f)*pitch,(j-originY+.5f)*pitch});
    }
    void dome(XY p,float rx,float ry,float height) {
        XY r{rx,ry};
        draw(p-r,p+r,[=](float &v,XY x){
            raise(v,height,square((x.x-p.x)/rx)+square((x.y-p.y)/ry));
        });
    }
    // Tapered pressure along one bone. Short sections follow the tail curve.
    void strand(XY p,XY end,float radius,float tip,float height,float finish) {
        float r=std::max(radius,tip);
        XY lo{std::min(p.x,end.x)-r,std::min(p.y,end.y)-r};
        XY hi{std::max(p.x,end.x)+r,std::max(p.y,end.y)+r};
        XY d=end-p;
        float inv=1.f/std::max(.000001f,dot(d,d));
        draw(lo,hi,[=](float &v,XY x){
            float t=sat(dot(x-p,d)*inv);
            XY delta=x-p-d*t;
            raise(v,height+(finish-height)*t,dot(delta,delta)/square(radius+t*(tip-radius)));
        });
    }
    // Short and broad components of tension keep the spine rounded and
    // retain ear tips and toes. Output rows also fade to zero at the guard.
    void finish(uint8_t *out) {
        constexpr float weight[]={.248f,.185f,.103f,.045f,.022f,.011f,.006f,.004f};
        float row[w];
        for(int y=0;y<h;++y) {
            auto &r=level[y];
            for(int x=7;x<w-7;++x) {
                float v=r[x]*weight[0];
                for(int i=1;i<=7;++i) v+=weight[i]*(r[x-i]+r[x+i]);
                row[x]=v;
            }
            std::fill_n(r,7,0.f);
            std::copy_n(row+7,w-14,r+7);
            std::fill_n(r+w-7,7,0.f);
        }
        std::fill_n(out,7*w,uint8_t(0));
        for(int y=7;y<h-7;++y) {
            for(int x=0;x<w;++x) {
                float v=weight[0]*level[y][x];
                for(int i=1;i<=7;++i) v+=weight[i]*(level[y-i][x]+level[y+i][x]);
                out[y*w+x]=uint8_t(255.f*sat(v)+.5f);
            }
        }
        std::fill_n(out+(h-7)*w,7*w,uint8_t(0));
    }
};

enum Ear {Pointed,Drop,Round,Bunny};
enum Tail {Hook,Wag,Brush,Plume,Bob,Taper,None};
struct Build {
    float hip,shoulder,mid,width,height,face,ear,earWidth,nose,thigh;
    Ear type;
    Tail tail;
    float tailWidth;
};
// Measurements in the orthographic side profile. Order matches SCSpecies.
constexpr Build shapes[]={
//   hip  shoulder  mid  depth  rise   head   ear  breadth snout  leg
    {.175f,.154f,-.071f,.171f,.154f,.224f,.172f,.093f,0.f,.081f,Pointed,Hook,.056f},
    {.189f,.158f,-.083f,.17f,.164f,.204f,.16f,.109f,.080f,.086f,Drop,Wag,.090f},
    {.226f,.158f,-.092f,.159f,.159f,.198f,.212f,.084f,.135f,.078f,Pointed,Brush,.145f},
    {.167f,.147f,-.064f,.177f,.156f,.195f,.240f,.069f,.029f,.108f,Bunny,Bob,.079f},
    {.22f,.172f,-.088f,.224f,.171f,.261f,.151f,.114f,.04f,.112f,Round,Brush,.184f},
    {.258f,.173f,-.113f,.198f,.142f,.213f,.101f,.076f,.122f,.099f,Round,Brush,.131f},
    {.28f,.21f,-.066f,.151f,.157f,.189f,.083f,.060f,.088f,.089f,Round,Taper,.095f},
    {.351f,.24f,-.053f,.133f,.169f,.177f,.102f,.069f,.099f,.077f,Round,Taper,.078f},
    {.18f,.135f,-.089f,.191f,.192f,.20f,.133f,.062f,.068f,.108f,Pointed,Plume,.17f},
    {.25f,.16f,-.055f,.170f,.13f,.183f,.107f,.063f,.108f,.082f,Round,Plume,.150f},
    {.149f,.114f,-.044f,.187f,.100f,.192f,.112f,.073f,.033f,.069f,Round,Bob,.046f},
    {.163f,.119f,-.033f,.179f,.100f,.173f,.075f,.063f,.067f,.072f,Drop,None,0},
    {.305f,.215f,-.107f,.177f,.183f,.211f,.202f,.085f,.168f,.089f,Pointed,Brush,.126f},
    {.257f,.19f,-.105f,.223f,.179f,.241f,.147f,.111f,.096f,.127f,Round,Bob,.073f}
};
static_assert(sizeof(shapes)/sizeof(*shapes)==SCSpeciesCount);
constexpr float turn=6.28318530718f;
float smooth(float u) {u=sat(u);return u*u*(3-2*u);}
float pulse(float u,float a,float b,float c) {
    return smooth((u-a)/(b-a))*(1-smooth((u-b)/(c-b)));
}
bool small(int family) {return family==SCSpeciesHamster || family==SCSpeciesGuineaPig;}

// The front paw lifts just before the corresponding hind paw tracks in.
// While planted, the projected paw moves backward exactly as far as the
// paper moves forward. The recovery curve has zero endpoint slopes, so
// world velocity is continuous at release and touchdown, even on a seek.
struct Step {
    float reach, air, roll, press;
};
Step foot(float angle,int family,bool fore,float near) {
    bool quick=small(family), spring=family==SCSpeciesRabbit;
    float advance=quick?.44f:.88f;
    float duty=spring ? (fore?.343f:.403f) : quick?.537f : family==SCSpeciesBear?.57f:.528f;
    float lag=spring ? .49f : quick?.173f : family==SCSpeciesBear?.118f:.141f;
    float phase=angle*(quick?2.f:1.f)/turn+(fore?0.f:lag)+(near<0 ? (spring?.058f:.50f):0.f);
    phase-=std::floor(phase);
    float u=sat((phase-duty)/(1-duty));
    float x=advance*(duty*.5f-phase+smooth(u));
    // The heel leaves first, followed by a flexed wrist and then the toes.
    float up=pulse(u,0,.48f,1);
    float roll=pulse(u,0,.232f,.605f)-.45f*pulse(u,.51f,.76f,1);
    float pressure=pulse(phase,0,.135f,duty);
    return {x,up,roll,pressure};
}

struct Walk {
    Skin &sheet;
    Build b;
    float yaw,front,t,clock,energy,baseline;
    int family;
    float slip=0, gather=0;
    // At either extreme we see a side profile. At the hidden U-turn the
    // nose tracks across the shoulders and the four feet fan out in depth.
    XY view(float x,float y,float side=0.f) const {
        return {x*yaw+side*front,y+baseline+front*(.147f*x-.028f)};
    }

    void tail(XY start,int links) {
        if (!links || b.tail==None) return;
        float amount=links/12.f;
        if (b.tail==Bob) {
            float r=b.tailWidth*(.47f+.53f*amount);
            sheet.dome(start+XY{-yaw*.075f,-.025f},r,r,.45f);
            return;
        }
        const int pieces=14;
        XY last=start;
        float r0=std::min(.065f,b.tailWidth),h0=.35f;
        for (int j=1;j<=pieces;++j) {
            float k=float(j)/pieces,v=k*amount;
            float lag=.65f*std::sin(clock*3.6f-v*2.85f)+.47f*std::sin(t-v*3.4f);
            float trail=.016f*std::sin(2*t-v*2.68f-.59f)*v;
            float x=0,y=0,r=b.tailWidth,force=.40f;
            switch (b.tail) {
                case Hook:
                    x=.323f*std::sin(v*2.11f)+.043f*v*lag;
                    y=-.408f*v*v-.061f*v-.05f*v*lag;
                    r*=1.f-.158f*k;
                    force=.45f-.142f*k;
                    break;
                case Wag:
                    x=.388f*v+.030f*v*lag;
                    y=-.039f*v-(.299f+.118f*std::sin(clock*8.7f-v*2.9f))*v*v;
                    r*=1.f-.28f*k;
                    force=.50f-.116f*k;
                    break;
                case Brush:
                    x=.48f*v;
                    y=(family==SCSpeciesWolf?.175f:-.085f)*v-.132f*v*v+.097f*v*lag;
                    r*=.52f+.53f*std::sin(2.79f*k);
                    if (family==SCSpeciesFox) r*=1.f-.55f*square(k);
                    if (family==SCSpeciesRaccoon) y+=.103f*v;
                    if (family==SCSpeciesRedPanda) y-=.13f*v;
                    force=.47f;
                    break;
                case Plume:
                    x=.417f*std::sin(2.58f*v)+.047f*v*lag;
                    y=-.547f*v+.065f*std::sin(5.6f*v);
                    if (family==SCSpeciesSkunk) x+=.051f*v;
                    r*=.45f+.55f*std::sin(2.35f*k);
                    force=.48f;
                    break;
                default:
                    x=.46f*v;
                    y=.147f*v+.074f*v*lag;
                    r*=1.f-.63f*k;
            }
            float sweep=b.tail==Plume?.402f*std::sin(2.18f*v):.25f*v;
            y=y*(1-.64f*gather)+trail;
            x+=.048f*gather*v;
            XY point=start+XY{-yaw*x-front*sweep,y+front*.067f*v};
            r*=.60f+.40f*amount;
            sheet.strand(last,point,r0,r,h0,force);
            last=point;
            r0=r;
            h0=force;
        }
    }
    void leg(bool fore,float side,XY pivot) {
        Step s=foot(t,family,fore,side);
        bool spring=family==SCSpeciesRabbit, quick=small(family);
        float mass=side>0 ? .61f : .385f;
        float paw=std::clamp(b.thigh*.908f,.057f,.082f);
        float length=fore?b.shoulder:b.hip;
        float gap=quick?.014f:.042f;
        float base=fore ? length+gap : -length-gap*.44f;
        float tuck=fore ? slip:gather;
        float move=s.reach*(1-.52f*tuck);
        // Constant sole height. The far shoulder projects slightly higher.
        // The entire paw and its feathered edge must fit above +.38.
        float floor=.273f-.93f*paw+(side<0?-.067f:0.f)-std::max(.0f,baseline);
        float arc=spring ? .152f : quick ? .071f : .119f;
        float z=floor-arc*s.air-.016f*tuck-.054f*front;
        float flex=s.roll;
        float toe=base+move;
        auto ankle=view(toe-(.020f-.018f*flex),z-.048f-.029f*flex,.119f*side);
        auto pad=view(toe,z,.128f*side);
        XY upper=pivot+XY{.11f*side*front,.015f*side};
        if (fore) {
            // Elbows turn toward the rib cage during the passing pose.
            XY elbow=view(b.shoulder-.026f+.53f*move-.033f*s.air,
                          .026f-.071f*s.air+.018f*side,.116f*side);
            sheet.strand(upper,elbow,b.thigh*1.09f,paw*1.07f,mass,mass*.85f);
            sheet.strand(elbow,ankle,paw*1.07f,paw*.97f,mass*.86f,mass*.82f);
        } else {
            // Thigh, bent knee and trailing hock keep the hind step distinct.
            XY knee=view(-b.hip+.025f+.47f*move+.035f*s.air,
                         -.001f-.039f*s.air+.016f*side,.110f*side);
            XY hock=view(base-.044f+.82f*move-.018f*flex,
                         .082f-.096f*s.air+.017f*side,.121f*side);
            sheet.strand(upper,knee,b.thigh*1.25f,paw*1.23f,mass,mass*.94f);
            sheet.strand(knee,hock,paw*1.20f,paw*.92f,mass*.91f,mass*.80f);
            sheet.strand(hock,ankle,paw*.89f,paw*.86f,mass*.80f,mass*.86f);
        }
        sheet.strand(ankle,pad,paw*.88f,paw*.92f,mass*.85f,mass*.906f);
        float reach=spring && !fore ? 1.49f : 1.216f;
        sheet.dome(pad,paw*reach,paw*.931f,mass*(.96f+.09f*s.press-.10f*s.air));
    }
    void ear(XY head,float side) {
        float flick=std::pow(std::max(0.f,std::cos(clock*2.4f+side*yaw)),12.f);
        float sway=.014f*std::sin(t-.62f+side*yaw)+.027f*flick;
        float spread=.53f*b.face+front*.012f;
        float r=b.earWidth;
        float ht=b.ear*(1-.39f*slip);
        XY base=head+XY{side*spread,-b.face*.55f};
        XY tip=base+XY{side*.038f-yaw*(.028f+sway+.056f*slip),-ht+.012f*side*yaw*std::cos(t)};
        if (b.type==Pointed) {
            sheet.strand(base,tip,r*1.17f,.026f,.65f,.47f);
        } else if (b.type==Bunny) {
            tip.x-=yaw*(.067f-.046f*side*yaw);
            auto mid=(base+tip)*.5f;
            sheet.strand(base,mid,r*.72f,r*1.13f,.54f,.55f);
            sheet.strand(mid,tip,r*1.13f,r*.80f,.55f,.46f);
        } else if (b.type==Round) {
            tip=base+XY{.034f*side-yaw*sway,-ht*.73f};
            sheet.dome(tip,r,r*.97f,.51f);
        } else {
            float along=(1-side*yaw)*.5f;
            base=head+XY{side*b.face*.64f,-b.face*.54f};
            tip=base+XY{side*(.045f+sway*.8f+along*.074f),ht*(.48f+.73f*along)};
            tip.x-=yaw*.025f;
            sheet.strand(base,tip,r*1.08f,r*.99f,.51f,.58f);
        }
    }

    void sculpt(int links) {
        bool spring=family==SCSpeciesRabbit,quick=small(family);
        float phase=quick?2*t:t;
        float impact=spring?.050f:quick?.009f:family==SCSpeciesBear?.014f:.018f;
        float rhythm=spring?t:2*phase;
        float chestLoad=impact*std::cos(rhythm-.91f);
        float hipLoad=impact*std::cos(rhythm+.68f);
        float nod=impact*.69f*std::cos(rhythm-1.14f);
        float forward=.012f*std::sin(phase+.74f);
        float weight=.012f*std::sin(phase+.39f);
        float back=b.mid-.018f-.009f*energy+.029f*(gather+slip);
        auto hip=view(-b.hip-forward,back+hipLoad*.72f-weight*.5f+.024f*gather);
        auto chest=view(b.shoulder+forward,back+chestLoad*.82f+weight*.6f+.025f*slip);
        auto center=view((b.shoulder-b.hip)*.5f,back+.22f*(hipLoad+chestLoad));
        auto head=view(b.shoulder+.091f+.016f*std::sin(phase+1.11f)+.044f*slip,
                       back-b.height+nod+.008f*std::cos(t)+.086f*slip);
        tail(hip+XY{-yaw*.108f,-.052f},links);
        leg(false,-1,hip);
        leg(true,-1,chest);
        float width=(b.hip+b.shoulder)*.50f+b.width*1.01f;
        sheet.dome(center,width*(1-.35f*front),b.width*(.965f-.10f*slip),.729f);
        sheet.dome(hip,b.width*(1-.27f*front),b.width*1.12f,.673f);
        sheet.dome(chest,b.width*1.04f,b.width*.987f,.690f);
        leg(false,1,hip);
        leg(true,1,chest);
        sheet.strand(chest,head,b.width*.71f,b.face*.71f,.645f,.76f);
        ear(head,-1);ear(head,1);
        sheet.dome(head,b.face*1.06f,b.face,.864f);
        if (family!=SCSpeciesCat) {
            auto muzzle=head+XY{yaw*(b.face*.645f+b.nose*.47f),b.face*.24f};
            sheet.dome(muzzle,.103f+b.nose*.63f,.097f,.63f);
            auto tip=muzzle+XY{yaw*(.074f+b.nose*.66f),-.019f};
            sheet.dome(tip,.049f,.043f,.54f);
        }
    }
};
} // namespace

int32_t sc_paper_relief(SCRoamFrame f,int32_t family,int32_t longEars,int32_t links,uint8_t *height,int32_t count) {
    if (!height || count<w*h || family<0 || family>=SCSpeciesCount || links<0 || links>12 ||
        (longEars!=0 && longEars!=1) || !(f.size>0.) || !std::isfinite(f.size+f.age+f.beat+f.direction+f.pace)) return 0;
    constexpr double tau=6.283185307179586;
    // All time-based secondary motion is periodic over 50 full turns.
    // Reducing first keeps small animation increments on long-running hosts.
    double clock=std::remainder(f.age,tau*50.);
    double cycle=std::remainder(f.beat,tau);
    if (!std::isfinite(f.age*4) || !std::isfinite(cycle) || !std::isfinite(f.elapsed)) return 0;
    auto shape=shapes[family];
    if (longEars) {
        if (family==SCSpeciesDog) {shape.type=Pointed;shape.ear=.244f;shape.earWidth=.118f;}
        else if (family==SCSpeciesRabbit) shape.ear=.384f;
        else if (family==SCSpeciesFox) shape.ear=.303f;
        else shape.ear*=1.24f;
    }
    // Shorter legs and low-slung heads shift a profile's center of mass.
    // Register each breed to the same patch without baking in either seam.
    constexpr float baseline[]={.0f,-.01f,0.f,-.02f,.015f,-.014f,-.076f,-.063f,.050f,.046f,-.069f,-.086f,-.015f,-.012f};
    static_assert(sizeof(baseline)/sizeof(*baseline)==SCSpeciesCount);
    float d=float(std::clamp(f.direction,-1.,1.));
    d=std::copysign(sat((std::abs(d)-.002f)/.998f),d);
    Skin surface;
    float base=baseline[family];
    if (shape.tail==Plume) base-=.09f*(1.f-links/12.f);
    Walk walk{surface,shape,d,1-d*d,float(cycle),float(clock),
              float(std::clamp(f.pace/f.size/2.7,0.,1.)),base,family};
    // Entry and exit use the existing stride, only the pressure changes.
    // The nose clears first and the rear paws and tail release later.
    if (f.move==SCRoamDive) {
        float u=float(std::clamp(f.elapsed/2.55,0.,1.));
        walk.slip=1-smooth((u-.67f)/.29f);
        walk.gather=1-smooth((u-.742f)/.258f);
    } else if (f.move==SCRoamEmerge) {
        float u=float(std::clamp(f.elapsed/2.15,0.,1.));
        walk.slip=smooth(u/.215f);
        walk.gather=smooth((u-.072f)/.278f);
    }
    walk.sculpt(links);
    surface.finish(height);
    return 1;
}
