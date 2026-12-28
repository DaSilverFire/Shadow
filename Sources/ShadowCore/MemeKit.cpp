// Small, fitted pieces for a pet to wear. Geometry is built once when a
// look is equipped. Subsequent frames use the ordinary 48-row skin buffer,
// including five prop rows unweighted on the actual pet.
#include "Flourishes.hpp"
#include <memory>
#include <vector>

struct SCMemeKit {
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices;
};

namespace {
using namespace shadow;
using RGB = uint32_t;
constexpr RGB ink = 0x24203d, navy = 0x3e3a77, sky = 0x44cdf9, milk = 0xfff4ce, white = 0xfffcf1,
              sun = 0xffc425, red = 0xf23f49, honey = 0xec862b, lime = 0xacfc38, mint = 0x44f0b9,
              leaf = 0x2caa61, plum = 0x6039c1, wheat = 0xe79946, cocoa = 0xa54c24;
constexpr int skull = 5, prop = 43;
constexpr double circle = 6.283185307179586;
V3 normalized(V3 a) { return a * (1. / std::max(1.e-12, length(a))); }
double raised(double v, double n) { return std::copysign(std::pow(std::abs(v), n), v); }

struct Tailor {
    SCMemeKit &mesh;
    const SCMemeFit &fit;
    const SCSetParts *pieces = nullptr;
    int action = SCFlourishNone;
    bool detail = false;

    // A piece is a whole object, including its highlights and moving parts.
    // Floor props belong to the action, never to the hat above them.
    bool include(int joint) const {
        if (!pieces) return true;
        if (detail) return pieces->detail == fit.kind;
        if (joint == 2) return pieces->back == fit.kind;
        if (joint < prop) return pieces->head == fit.kind;
        bool worn = false;
        switch (fit.kind) {
        case SCFlourishGnarp: case SCFlourishGeeble: case SCFlourishToast:
        case SCFlourishWow: case SCFlourishStack: case SCFlourishCheer:
            worn = true; break;
        case SCFlourishBonk: case SCFlourishHuh: case SCFlourishSushi:
            worn = joint == prop; break;
        case SCFlourishBanana:
            worn = joint < prop + 2; break;
        default: break;
        }
        return (worn ? pieces->head : action) == fit.kind;
    }

    void vertex(int joint, RGB color, V3 p, V3 n) {
        mesh.vertices.push_back({{float(p.x), float(p.y), float(p.z)}, {float(n.x), float(n.y), float(n.z)},
                                 {float(color >> 8), float(color & 255)}, {uint8_t(joint),0,0,0}, {255,0,0,0}});
    }
    void connect(uint32_t first, int rings, int sides, bool closed = false) {
        for (int i = 0; i < rings; ++i) {
            const uint32_t next = first + (closed && i+1 == rings ? 0 : (i+1)*sides);
            for (int j = 0; j < sides; ++j) {
                const uint32_t k = (j+1)%sides;
                const uint32_t a = first + i*sides + j, b = first + i*sides + k;
                mesh.indices.insert(mesh.indices.end(), {a, b, next+k, a, next+k, next+j});
            }
        }
    }
    // Exponent below one rounds the edges of a box. Compute the actual
    // normal of each superellipsoid to keep tiny moving highlights stable.
    void oval(int joint, RGB color, V3 center, V3 r, double tilt = 0, double box = 1, int sides = 16,
              double pitch = 0) {
        if (!include(joint)) return;
        const auto first = uint32_t(mesh.vertices.size());
        const int rings = std::max(6, sides/2);
        const auto rotation = matrix(turnBy(pitch, tilt, 0));
        for (int i = 0; i <= rings; ++i) {
            const double a = circle*(i/double(rings)-.5)*.5;
            const double width = i > 0 && i < rings ? std::cos(a) : 0;
            for (int j = 0; j < sides; ++j) {
                const double t = circle*j/sides;
                const V3 u{width*std::cos(t), width*std::sin(t), std::sin(a)};
                const V3 p{r.x*raised(u.x,box), r.y*raised(u.y,box), r.z*raised(u.z,box)};
                const V3 n{raised(u.x,2-box)/r.x, raised(u.y,2-box)/r.y, raised(u.z,2-box)/r.z};
                vertex(joint, color, center + rotation*p, rotation*normalized(n));
            }
        }
        connect(first,rings,sides);
    }
    void bead(int joint, RGB color, V3 p, double r, int sides = 12) {
        oval(joint,color,p,{r,r,r},0,1,sides);
    }
    template <class Track>
    void tube(int joint, RGB color, double radius, int steps, Track line, bool loop = false, int sides = 8) {
        if (!include(joint)) return;
        const auto first = uint32_t(mesh.vertices.size());
        V3 axis{0, -1, 0};
        for (int i = 0; i <= steps - int(loop); ++i) {
            const double t = double(i)/steps;
            const V3 middle = line(t);
            const V3 tangent = normalized(line(loop ? t+.0005 : std::min(1.,t+.0005)) -
                                          line(loop ? t-.0005 : std::max(0.,t-.0005)));
            if (std::abs(dot(axis,tangent)) > .985)
                axis = std::abs(tangent.z) > .8 ? V3{1,0,0} : V3{0,0,1};
            const V3 r = normalized(cross(tangent,axis));
            axis = cross(r,tangent);
            for (int j = 0; j < sides; ++j) {
                const double a = circle*j/sides;
                const V3 normal = r*std::cos(a)+axis*std::sin(a);
                vertex(joint,color,middle+normal*radius,normal);
            }
        }
        connect(first,steps,sides,loop);
    }
    void stick(int j, RGB color, V3 a, V3 b, double width) {
        tube(j,color,width,1,[&](double t){ return a + (b-a)*t; });
        for (V3 point : {a,b}) bead(j,color,point,width,8);
    }

    void visitors(bool dog) {
        const double h = fit.crown;
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const int j = prop+i;
            const V3 start{.15*s, -.824, h-.083};
            oval(skull,dog ? navy : leaf,start+V3{0,0,.038},{.126,.112,.072});
            const auto line = [&](double u) {
                const double x = dog ? .19*u*u+.031*std::sin(3.1*u) : .097*u*u-.041*std::sin(3.1*u);
                return start+V3{s*x, -.07*u, (dog ? .525 : .687)*u};
            };
            tube(j,dog ? mint : lime,.037,12,line);
            const V3 bulb = line(1);
            bead(j,dog ? plum : leaf,bulb,.136,18);
            bead(j,dog ? sun : lime,bulb+V3{0,-.035,.016},.119,18);
            bead(j,white,bulb+V3{-.042,-.131,.071},.036);
            if (dog) {
                tube(j,sky,.022,24,[&](double t) {
                    return bulb+V3{.187*std::cos(t*circle),.16*std::sin(t*circle),s*.064*std::cos(t*circle)};
                },true);
            } else {
                bead(j,mint,line(.38),.056);
                bead(j,mint,line(.53),.048);
            }
        }
        // A comet tiara for the cat, a small saucer on the dog's back.
        if (dog) {
            const V3 center{0,.354,fit.back+.075};
            oval(2,plum,center,{.542,.414,.134},0,1,24);
            oval(2,sky,center+V3{0,0,.084},{.276,.271,.227},0,1,20);
            oval(2,navy,center+V3{0,0,.037},{.388,.317,.076});
            bead(2,white,center+V3{.146,-.143,.224},.045);
            for (int i = 0; i < 10; ++i)
                bead(2,i%2 ? mint : sun,center+V3{.505*std::cos(i*circle/10),.38*std::sin(i*circle/10),.011},.046);
        } else {
            detail = true;
            const V3 gem{0,-1.067,h-.125};
            oval(skull,plum,gem,{.136,.071,.119},0,.65);
            oval(skull,mint,gem+V3{0,-.057,.004},{.077,.039,.084});
            for (double s : {-1.,1.})
                stick(skull,plum,gem+V3{.077*s,.042,.003},gem+V3{.183*s,.132,.056},.041);
        }
    }
    void keys() {
        // Cobalt headphones and a cream octave on a sea-green case.
        tube(skull,ink,.058,28,[&](double u) {
            return V3{(fit.width+.032)*std::cos(3.14159*u),-.651,1.526+(fit.crown-1.443)*std::sin(3.14159*u)};
        });
        for (double s : {-1.,1.}) {
            const V3 base{s*fit.width,-.663,1.535};
            oval(skull,ink,base,{.141,.237,.242});
            oval(skull,sky,base+V3{s*.081,0,0},{.125,.209,.217},0,.8);
            bead(skull,navy,base+V3{s*.15,-.049,0},.092);
        }
        oval(prop,0x21808d,{0,-1.096,.067},{.876,.27,.072},0,.22,24);
        oval(prop,ink,{0,-1.12,.104},{.787,.204,.032},0,.21);
        for (int i = 0; i < 10; ++i) {
            const double x = (i-4.5)*.149;
            const int moving = i == 1 || i == 2 ? prop+1 : i == 7 || i == 8 ? prop+2 : prop;
            oval(moving,milk,{x,-1.129,.131},{.071,.18,.031},0,.18,12);
            if (i != 2 && i != 6 && i != 9)
                oval(prop,ink,{x+.075,-1.032,.175},{.046,.117,.037},0,.23,12);
        }
        for (double s : {-1.,1.}) {
            bead(prop,red,{s*.815,-1.067,.126},.039);
            bead(prop,sun,{s*.815,-1.169,.126},.035);
        }
    }
    void banana() {
        const V3 at{0,-.696,fit.crown-.048};
        oval(skull,sun,at,{.488,.357,.211},0,.78);
        // The top of the peel curves over the forehead. Its two leaves
        // swing independently, clear of either ear and the original eyes.
        tube(skull,sun,.195,16,[&](double u) { return at+V3{.289*u*u,.067*u,.049+.556*u-.126*u*u}; });
        stick(skull,cocoa,at+V3{.278,.065,.47},at+V3{.396,.103,.549},.092);
        oval(skull,0xffeb73,at+V3{.054,-.174,.2},{.128,.044,.253},26,.85);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const V3 flap = at+V3{s*.358,-.267,-.025};
            oval(prop+i,sun,flap,{.359,.153,.133},s*27,.80,18);
            oval(prop+i,milk,flap+V3{0,-.019,.038},{.255,.126,.084},s*27);
            for (int k = 0; k < 3; ++k)
                bead(prop+i,honey,flap+V3{(.074+.041*k)*s,-.105,-.08},.016);
            oval(prop+2+i,sky,{s*.343,-1.244,1.252},{.084,.066,.146},-s*8);
            bead(prop+2+i,white,{s*.345-.018,-1.302,1.287},.026);
        }
    }
    void toast() {
        // A pinched slice of toast with a rounded crown, cut all the way
        // through. The wearer can turn around without exposing a filled disk.
        const double w = fit.width;
        const auto edge = [&](double t) {
            const double a = t*circle, u = std::sin(a), v = std::cos(a);
            const double shoulder = .09*std::exp(-std::pow((u-.54)/.23,2));
            return V3{(w+.074+shoulder)*raised(v,.438),-.699,1.49+.668*raised(u,.464)+.048*u*u};
        };
        tube(skull,cocoa,.143,84,edge,true,12);
        tube(skull,wheat,.128,84,[&](double t){ return edge(t)+V3{0,-.045,0}; },true,12);
        tube(skull,milk,.119,84,[&](double t){
            const auto p = edge(t);
            return V3{p.x*.941,p.y-.067,1.49+.946*(p.z-1.49)};
        },true,12);
        const V3 butter{.222,-.887,2.183};
        oval(prop,sun,butter,{.204,.09,.144},-16,.37,20);
        oval(prop,0xffed89,butter+V3{-.009,-.042,.027},{.181,.068,.126},-16,.37,20);
        for (int i = 0; i < 6; ++i) {
            const auto p = edge(.404+.123*i);
            bead(skull,wheat,{p.x*.979,p.y-.179,1.49+.96*(p.z-1.49)},.023+i%2*.01);
        }
    }
    void wow() {
        // An enamel speech-bubble badge. It springs up into a little
        // hand-lettered "WOW" during the sideways glance.
        const V3 at{0,-.856,fit.crown+.12};
        const auto sticker = [&](RGB color, double y, double scale) {
            oval(prop,color,at+V3{0,y,0},{.556*scale,.063,.229*scale},0,.631,24);
            oval(prop,color,at+V3{-.116,y+.016,-.163*scale},{.113*scale,.044,.135*scale},-28,.41);
        };
        sticker(ink,.032,1.07);
        sticker(white,-.021,1.);
        for (double x : {-.31,.31}) {
            const V3 points[] = {{-.128,0,.102},{-.069,0,-.098},{0,0,.015},{.069,0,-.098},{.128,0,.102}};
            const V3 center = at+V3{x,-.092,0};
            for (int k = 0; k < 4; ++k) stick(prop,ink,center+points[k],center+points[k+1],.031);
        }
        tube(prop,red,.034,20,[&](double t) {
            return at+V3{.105*std::cos(circle*t),-.094,.106*std::sin(circle*t)};
        },true);
    }
    void fetch() {
        // A striped terry headband, with a pair of short tied ends.
        for (int i = 0; i < 3; ++i) {
            tube(skull,i == 1 ? white : red,.044,48,[&](double u) {
                const double a = circle*u;
                return V3{fit.width*.946*std::cos(a),-.705+.52*std::sin(a),
                          fit.crown-.249+i*.061+.026*std::cos(a)};
            },true);
        }
        const V3 knot{-.934*fit.width,-.756,fit.crown-.201};
        for (double s : {-1.,1.})
            oval(skull,red,knot+V3{-.141,0,.089*s},{.203,.067,.068},s*29,.69);
        bead(skull,white,knot,.108);
        const V3 center{0,fit.tipY-.132,1.115};
        bead(prop,0xb9ed2c,center,.197,24);
        tube(prop,white,.013,42,[&](double t) {
            const double a=circle*t, h=.561*std::cos(2*a);
            return center+V3{std::cos(a)*std::cos(h),std::sin(h),std::sin(a)*std::cos(h)}*.198;
        },true);
    }
    void snoop() {
        // A tubular snack tin and a pair of curled potato chips, strapped
        // across the shoulders. A third chip comes back on the nose.
        const V3 center{0,.353,fit.back+.126};
        oval(2,red,center,{.501,.202,.212},0,.34,24);
        for (double s : {-1.,1.}) {
            oval(2,milk,center+V3{.461*s,0,0},{.066,.216,.221},0,.48);
            oval(2,ink,center+V3{.505*s,0,0},{.034,.175,.179},0,.68);
            oval(2,sun,center+V3{.547*s,0,.098},{.172,.088,.188},s*21);
        }
        const V3 nose{0,fit.tipY-.012,1.435};
        oval(prop,sun,nose,{.133,.105,.058},9,.85);
        oval(prop,milk,nose+V3{.017,.006,.025},{.102,.087,.044},9);
        // The same tiny potato chip makes a recognisable cap badge.
        const V3 cap{0,-.812,fit.crown+.028};
        oval(skull,red,cap,{.418,.335,.214},-9,.7);
        oval(skull,red,cap+V3{0,-.221,-.054},{.434,.33,.062},-9,.61);
        oval(skull,sun,cap+V3{-.05,-.305,.079},{.115,.061,.094},-26);
    }


    // The smaller costumes keep a distinctive accessory visible on the
    // normal walk. Props on the floor pop out only for their own action.
    void ring(int joint, RGB color, V3 at, double radius, double wire, double depth = 1) {
        tube(joint,color,wire,32,[&](double u) {
            return at + V3{radius*std::cos(u*circle),radius*depth*std::sin(u*circle),0};
        },true);
    }
    void sparkle(int joint, V3 at, double size, RGB tint) {
        // Taper the four rays to a point, even at the smallest preview size.
        for (int i=0; i<2; ++i)
            oval(joint,tint,at,{.058*size,.041*size,.159*size},i*90.,1.62,24);
        bead(joint,tint,at,.056*size);
        bead(joint,white,at+V3{0,-.036*size,0},.027*size);
    }
    void earphones(RGB color, RGB center) {
        const double wide = fit.width + .02;
        tube(skull,ink,.062,36,[&](double u) {
            const double a = u*circle*.5;
            return V3{wide*std::cos(a),-.665,1.597+(fit.crown-1.521)*std::sin(a)};
        });
        for(double s : {-1.,1.}) {
            const V3 at{wide*s,-.665,1.55};
            oval(skull,ink,at,{.131,.232,.247});
            oval(skull,color,at+V3{s*.073,-.007,0},{.127,.198,.215},0,.72);
            oval(skull,center,at+V3{s*.169,-.007,0},{.052,.117,.139});
            bead(skull,white,at+V3{s*.199,-.071,.048},.032);
        }
    }
    void drums() {
        earphones(0x00b3a7,sun);
        for (int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const V3 c{.371*s,-.979,.139};
            oval(prop,cocoa,c,{.306,.303,.132},0,.43,24);
            oval(prop,i?0x029f9e:0xf44644,c,{.303,.31,.114},0,.34,24);
            for(int n=0;n<10;++n){
                const double a=circle*n/10.;
                const V3 q=c+V3{.301*std::cos(a),.301*std::sin(a),0};
                stick(prop,sun,q-V3{0,0,.095},q+V3{0,0,.081},.024);
            }
            ring(prop,milk,c+V3{0,0,.089},.308,.029);
            ring(prop,ink,c-V3{0,0,.092},.291,.026);
            oval(prop+1+i,milk,c+V3{0,0,.111},{.307,.307,.034},0,.66,28);
            ring(prop+1+i,wheat,c+V3{0,0,.134},.228,.012);
        }
        oval(prop,ink,{0,-.973,.123},{.19,.065,.052},0,.32);
    }
    void huh() {
        const V3 base{0,-.793,fit.crown+.105};
        bead(prop,ink,base,.068);
        bead(prop,sun,base+V3{0,-.026,.007},.06);
        // A rounded question mark. The back layer is a dark enamel rim.
        for (int pass=0;pass<2;++pass) {
            const V3 o=base+V3{0,-.037*pass,.116};
            const RGB color=pass?sun:ink;
            const double r=pass?.049:.074;
            tube(prop,color,r,32,[&](double u){
                const double a=(.5-.692*u)*circle;
                return o+V3{.157*std::cos(a),0,.217+.147*std::sin(a)};
            });
            stick(prop,color,o+V3{-.157,0,.217},o+V3{-.158,0,.205},r);
            stick(prop,color,o+V3{.055,0,.078},o+V3{.002,0,.031},r);
            stick(prop,color,o+V3{.002,0,.031},o+V3{0,0,.009},r);
        }
        for(int i=0;i<2;++i){
            const double s=i?-1.:1.;
            const V3 at{.846*s,-.928,1.942};
            oval(prop+i+1,i?mint:sky,at,{.049,.051,.172},s*24,.7);
            bead(prop+i+1,i?mint:sky,at-V3{.105*s,0,.231},.052);
        }
    }
    void flame(int joint, RGB tint, V3 at, double r, double height, double lean) {
        if (!include(joint)) return;
        // Bend each paper flame at its waist with a finer curl at the top.
        const int sides=18, rings=14;
        const auto first=uint32_t(mesh.vertices.size());
        const auto edge=[&](double t) { return r*std::sqrt(t)*(1-t)*(3.34-1.97*t); };
        const auto bow=[&](double t) { return lean*(.48*std::sin(6.1*t)+t*t); };
        for(int i=0;i<=rings;++i) {
            const double t=double(i)/rings, a=std::max(0.,t-.005), b=std::min(1.,t+.005);
            for(int j=0;j<sides;++j) {
                const double u=std::cos(circle*j/sides), v=std::sin(circle*j/sides);
                const double slope=(edge(b)-edge(a)+u*(bow(b)-bow(a)))/((b-a)*height);
                vertex(joint,tint,at+V3{bow(t)+u*edge(t),v*edge(t)*.61,t*height},
                       normalized({u,v/.61,-slope}));
            }
        }
        connect(first,rings,sides);
    }
    void sip(){
        const V3 c{0,-1.217,.586};
        // A little tea leaf pin with its own steam curl.
        const V3 pin{-.22,-.959,fit.crown-.029};
        oval(skull,leaf,pin,{.082,.05,.186},-41);
        oval(skull,mint,pin+V3{.123,0,.018},{.079,.044,.122},41);
        bead(skull,white,pin+V3{.061,-.02,-.064},.063);
        oval(prop,0x2aa69b,c,{.246,.211,.191},0,.52,28);
        ring(prop,white,c+V3{0,0,.17},.229,.028,.926);
        ring(prop,navy,c-V3{0,0,.173},.197,.023,.87);
        oval(prop,0x763a24,c+V3{0,0,.171},{.221,.198,.016});
        tube(prop,milk,.038,22,[&](double t){
            return c+V3{.23+.137*std::sin(t*.5*circle),0,.124*std::cos(t*.5*circle)};
        });
        for(double s:{-1.,1.}) oval(prop,milk,c+V3{.042*s,-.207,0},{.055,.017,.093},s*39);
        for (int i=0;i<2;++i){
            const double s=i?-1.:1.;
            const V3 foot{s*.936,-.721,.017};
            // Two paper flames curl at the far sides, well clear of the paws.
            flame(prop+1+i,0xf13e39,foot,.241,.862,-s*.186);
            flame(prop+1+i,0xff7b24,foot+V3{.139*s,0,.013},.133,.513,.121*s);
            flame(prop+1+i,0xff9126,foot+V3{-.151*s,-.022,.031},.119,.574,.104*s);
            flame(prop+1+i,sun,foot+V3{.007*s,-.077,.016},.196,.612,.121*s);
            flame(prop+1+i,milk,foot+V3{0,-.164,.018},.094,.365,-s*.07);
            tube(prop+3+i,white,.024,17,[&](double t){
                return c+V3{s*(.073+.041*std::sin(circle*t)),0,.249+.265*t};
            });
        }
    }
    void bonk(){
        // A padded toy hammer comes down on a spring-loaded button.
        const V3 top{0,-.719,fit.crown+.013};
        oval(skull,navy,top,{.269,.219,.077},0,.61,24);
        oval(skull,sun,top+V3{0,0,.049},{.231,.204,.053},0,.59);
        oval(prop,red,top+V3{0,0,.11},{.17,.151,.096},0,.7);
        bead(prop,white,top+V3{-.068,-.103,.163},.029);
        const V3 h=top+V3{0,0,.388};
        stick(prop+1,wheat,h+V3{.12,0,0},h+V3{.935,0,0},.063);
        oval(prop+1,0x295393,h+V3{.78,0,0},{.222,.093,.091},0,.53);
        oval(prop+1,sky,h,{.191,.169,.193},0,.6,24);
        for (double s : {-1.,1.}) {
            oval(prop+1,navy,h+V3{0,0,.164*s},{.217,.18,.041},0,.6);
            oval(prop+1,sun,h+V3{0,0,.204*s},{.198,.171,.037},0,.55);
        }
        sparkle(prop+1,h+V3{0,-.171,0},.9,white);
    }

    void song(){
        earphones(plum,sky);
        const V3 top{.435,-1.39,1.058};
        oval(prop,navy,{.435,-1.39,.048},{.227,.207,.047},0,.61);
        ring(prop,mint,{.435,-1.39,.056},.207,.021,.91);
        stick(prop,ink,{.435,-1.39,.044},top,.049);
        stick(prop,sky,top-V3{0,0,.347},top,.074);
        oval(prop+1,ink,top,{.146,.145,.212},0,.79,20);
        for (int i=-2;i<=2;++i)
            ring(prop+1,i?0x8cc3dc:mint,top+V3{0,0,i*.054},.145-.006*i*i,.019);
        oval(prop+1,white,top+V3{-.072,-.108,.096},{.019,.022,.068},14);
        for(int i=0;i<3;++i) {
            const int j=prop+2+i;
            const V3 c{0,0,0};
            const RGB col=i==1?sun:i==0?mint:0xff7dba;
            oval(j,col,c,{.118,.06,.082},-26);
            stick(j,col,{.095,0,.014},{.095,0,.315},.028);
            stick(j,col,{.095,0,.315},{.223,0,.249},.037);
        }
    }
    void dive(){
        // A two-tone wool ski cap and a little bell.
        const V3 h{0,-.758,fit.crown-.017};
        oval(skull,red,h,{.378,.339,.252},0,.89,28);
        ring(skull,white,h-V3{0,0,.049},.35,.07,.92);
        bead(skull,white,h+V3{.047,0,.275},.118,18);
        for(int i=-3;i<=3;++i) {
            const double x=.096*i;
            bead(skull,i%2 ? sun:milk,h+V3{x,-.308+.91*x*x,.079},.031,8);
        }
        const V3 c{0,-1.169,.184};
        oval(prop,0x89bffc,c,{.916,.606,.181},0,.7,28);
        oval(prop,0xeaf8ff,c+V3{0,-.038,.092},{.906,.594,.222},0,.73,28);
        for(int i=-3;i<=3;++i) {
            const double x=i*.201;
            bead(prop,white,c+V3{x,-.329+.31*x*x,.207-.053*(i%2)},.244,18);
        }
        for(int i=0;i<4;++i) {
            bead(prop+1+i,0xd6f2ff,{},i%2?.096:.147,16);
            bead(prop+1+i,white,{-.039,-.037,.028},i%2?.062:.106);
        }
    }
    void phone(){
        // A padded messenger case with a lens-shaped enamel clasp.
        const V3 at{0,.367,fit.back+.081};
        oval(2,0x384370,at,{.314,.223,.109},0,.42,20);
        oval(2,0x5ee2bb,at+V3{0,.018,.056},{.282,.183,.069},0,.46);
        bead(2,sun,at+V3{0,-.172,.084},.056);
        const V3 c{0,-1.12,.641};
        oval(prop,ink,c,{.41,.067,.239},0,.23,24);
        oval(prop,0x676bf1,c-V3{0,.02,0},{.392,.063,.221},0,.28,24);
        oval(prop,sky,c+V3{0,.028,0},{.374,.057,.207},0,.33,24);
        oval(prop,navy,c+V3{-.242,-.081,.069},{.127,.027,.13},0,.29);
        for(int i=0;i<2;++i){
            const V3 lens=c+V3{-.297+i*.111,-.109,.126-i*.115};
            ring(prop,white,lens,.04,.01);
            oval(prop,ink,lens,{.059,.027,.059});
            bead(prop,sky,lens-V3{.017,.026,-.017},.016);
        }
        for(int i=0;i<3;++i) {
            const double h=1.771*i;
            bead(prop,milk,c+V3{.156+.064*std::cos(h),-.074,.056+.053*std::sin(h)},.031);
        }
        oval(prop,milk,c+V3{.136,-.082,-.034},{.082,.018,.061});
        sparkle(prop+1,c+V3{-.188,-.135,.142},2.83,white);
    }
    void maple(int joint, V3 at, double scale, RGB tint) {
        for(int i=-2;i<=2;++i) {
            const V3 delta=matrix(turnBy(0,i*38.,0))*V3{0,0,.108*scale};
            oval(joint,tint,at+delta,V3{.069,.032,.145-.022*std::abs(i)}*scale,i*38.,1.18);
        }
        stick(joint,cocoa,at-V3{0,0,.109*scale},at+V3{0,0,.122*scale},.013*scale);
    }
    void leaves(){
        maple(skull,{-.062,-.946,fit.crown-.014},1.36,0xe35127);
        constexpr RGB palette[]={0xf1b524,0xd53919,0xf19c2d,0xe95034,0x7acc52};
        for(int i=0;i<5;++i)
            maple(prop+i,{},1.37-.143*(i%3),palette[i]);
    }
    void stack(){
        // Thin pancakes, syrup spilling over the edge and one pat of butter.
        const V3 c{0,-.872,fit.crown+.054};
        for(int i=0;i<3;++i) {
            const V3 at=c+V3{.018*(i-1),.043*i,.092*i};
            const int j=i==2?prop:skull;
            oval(j,0xffdb86,at,{.346,.308,.062},0,.62,24);
            ring(j,honey,at+V3{0,0,.027},.322,.028,.914);
            oval(j,i==2?0xaa4b1c:wheat,at+V3{0,0,.043},{.315,.283,.034},0,.79,24);
        }
        for(int i=0;i<3;++i){
            const V3 q=c+V3{.17*(i-1),-.203-.062*(i%2),.207};
            oval(prop,0xc4631a,q,{.041,.056,.086-.017*i});
        }
        oval(prop+1,sun,c+V3{.01,.054,.306},{.149,.124,.083},0,.32,20);
        oval(prop+1,milk,c+V3{.006,.054,.368},{.142,.124,.034},0,.45);
    }
    void carrot(int joint, V3 at, double scale) {
        oval(joint,0xfa7420,at,V3{.159,.151,.292}*scale);
        oval(joint,honey,at-V3{0,0,.193*scale},V3{.096,.112,.264}*scale);
        for(int i=-1;i<=1;++i)
            oval(joint,i?leaf:lime,at+V3{.067*i,0,.342-.034*std::abs(i)}*scale,
                 V3{.063,.058,.149}*scale,28*i);
        for(int i=-1;i<=1;++i){
            const V3 q=at+V3{.042*i,-.142+.019*std::abs(i),.107*i}*scale;
            oval(joint,cocoa,q,V3{.065,.019,.012}*scale,6*i);
        }
    }
    void crunch(){
        carrot(skull,{-.433,-1.033,fit.crown-.201},.504);
        // Dinner held with both front paws, leaves at the far end.
        carrot(prop,{0,-1.199,.73},1.13);
        for(int i=0;i<3;++i) bead(prop+1+i,i==1?0xf07423:sun,{},i==1?.054:.039);
    }
    void magic(){
        // A small bow and two star-tipped pins stay visible between performances.
        const V3 c{0,-1.017,fit.crown-.076};
        for(double s:{-1.,1.}){
            oval(skull,0xbc68f6,c+V3{.126*s,0,0},{.127,.06,.104},s*18,.64);
            sparkle(skull,c+V3{.132*s,-.049,.022},.482,sun);
        }
        bead(skull,milk,c-V3{0,.031,0},.071);
        const V3 base{0,-.688,.086};
        oval(prop,0x332769,base+V3{0,0,.17},{.886,.785,.249},0,.56,32);
        ring(prop,red,base+V3{0,0,.293},.839,.079,.92);
        ring(prop,ink,base+V3{0,0,.39},.823,.216,.96);
        ring(prop,plum,base+V3{0,0,.402},1.011,.055,.96);
        for(int i=0;i<4;++i)
            sparkle(prop+1+i,{},i%2?1.176:1.61,i%2?mint:sun);
    }
    void moon(){
        // A crescent clip and a bowl of springy rice dough.
        const V3 at{0,-.993,fit.crown+.08};
        tube(skull,sun,.082,29,[&](double u) {
            const double a=circle*(.152+.696*u);
            return at+V3{.194*std::cos(a),0,.191*std::sin(a)};
        });
        sparkle(skull,at+V3{.113,0,.006},.796,white);
        const V3 c{0,-.982,.165};
        oval(prop,0x4059ac,c,{.453,.341,.163},0,.69,28);
        ring(prop,sky,c+V3{0,0,.086},.424,.032,.789);
        ring(prop,sun,c+V3{0,0,.139},.428,.033,.763);
        ring(prop,navy,c-V3{0,0,.114},.347,.043,.776);
        for(int i=-2;i<=2;++i)
            bead(prop,milk,c+V3{i*.143,-.337+.83*i*i*.013,0},.024);
        oval(prop+1,white,c+V3{0,0,.206},{.257,.213,.154},0,.86,24);
        for(int i=0;i<2;++i){
            bead(prop+1,ink,c+V3{(i?-.078:.078),-.206,.224},.023);
            oval(prop+1,0xe88595,c+V3{(i?-.128:.128),-.185,.193},{.033,.013,.017});
        }
        for(int i=0;i<2;++i) sparkle(prop+2+i,{},1.069,i?mint:sun);
    }

    void sprig(int joint, V3 at, double size) {
        stick(joint,0x477830,at,at+V3{-.09,0,.203}*size,.025*size);
        for(int i=-1;i<=1;++i) {
            const double a=i*52.+7.;
            const V3 d=matrix(turnBy(0,a,0))*V3{0,0,.143*size};
            const auto root=at+V3{-.024*i,-.009*i,.053}*size;
            oval(joint,i==1 ? 0xaecf39 : i ? leaf : 0x6dbb43,root+d,V3{.081,.046,.167}*size,a,1.24);
            stick(joint,0xe9ef88,root,root+d*1.31+V3{0,-.041,0}*size,.012*size);
        }
    }
    void buffet() {
        sprig(skull,{-.104,-.923,fit.crown-.061},1.18);
        // The halves pivot outwards when the culm splits. A light cut
        // surface and a single dark node stay legible at pointer scale.
        for(int j=0;j<2;++j) {
            const double s=j ? -1. : 1.;
            const int joint=prop+j;
            const V3 at{.306*s,-1.176,.65};
            oval(joint,0x7dbf36,at,{.319,.091,.096},0,.48,24);
            oval(joint,0xd0e761,at+V3{.097*s,0,0},{.034,.115,.112},0,.63);
            oval(joint,0x507935,at+V3{.061*s,0,0},{.012,.103,.104},0,.63);
            oval(joint,0xeff899,at+V3{.316*s,0,0},{.014,.073,.078});
        }
        sprig(prop,{.49,-1.169,.687},.84);
        for(int j=0;j<3;++j)
            oval(prop+2+j,j==1 ? lime : leaf,{},{.043,.024,.097},j*53.,1.28);
    }
    void fierce() {
        const V3 centre{-.166,-1.018,fit.crown+.014};
        for(int i=0;i<8;++i) {
            const double a=i*45.;
            oval(skull,i%2 ? 0xffb72c : 0xffe145,centre+matrix(turnBy(0,a,0))*V3{0,0,.142},
                 {.073,.04,.109},a);
        }
        bead(skull,0x904223,centre+V3{0,-.052,0},.111);
        for(int i=0;i<5;++i)
            bead(skull,0xffcd5d,centre+V3{.067*std::cos(i*circle/5),-.143,.067*std::sin(i*circle/5)},.016,8);
        oval(prop,sun,{},{.204,.145,.136},0,1,24);
        for(double s : {-1.,1.}) {
            oval(prop,ink,{.064*s,0,0},{.055,.144,.138});
            bead(prop,ink,{-.17,s*.066,.021},.037);
            stick(prop,ink,{-.126,s*.028,.079},{-.165,s*.098,.182},.012);
            bead(prop,ink,{-.165,s*.098,.182},.021);
            oval(prop+(s>0?1:2),0xb4eeff,{.056,.045*s,.175},{.074,.048,.146},26,1,16,19*s);
        }
        stick(prop,ink,{.14,0,0},{.251,0,0},.022);
    }
    void sushi() {
        const V3 tray{0,-.75,fit.crown-.025};
        oval(skull,0x223547,tray,{.436,.303,.061},0,.54,24);
        ring(skull,0x50cfbb,tray+V3{0,0,.009},.411,.028,.69);
        const auto c=tray+V3{0,0,.123};
        oval(prop,white,c,{.33,.218,.113},0,.62,24);
        oval(prop,0xff754e,c+V3{0,0,.089},{.388,.237,.084},0,.56,28);
        for(int i=-2;i<=2;++i) {
            const auto stripe=c+V3{.129*i,0,.089};
            tube(prop,0xffd39e,.016,21,[=](double t) {
                const double u=t*.5*circle;
                return stripe+V3{.041*std::cos(u),.23*std::cos(u),.077*std::sin(u)};
            });
        }
        oval(prop,0x1d3c39,c+V3{0,0,.055},{.09,.253,.143},0,.35,24);
        for(int i=0;i<2;++i) sparkle(prop+1+i,{},.837,i ? sun : mint);
    }
    void lantern() {
        const V3 blossom{.028,-.999,fit.crown+.006};
        for(int i=0;i<5;++i) {
            const double a=i*72.;
            oval(skull,i%2 ? 0xff7289 : 0xff947e,blossom+matrix(turnBy(0,a,0))*V3{0,0,.104},
                 {.081,.046,.109},a);
        }
        bead(skull,sun,blossom+V3{0,-.05,0},.073);
        stick(prop,0x623123,{-.414,-1.112,.885},{.414,-1.112,.885},.029);
        for(double s : {-1.,1.}) stick(prop+1,0x933926,{0,-1.112,.883},{s*.138,-1.129,.704},.015);
        const V3 globe{0,-1.13,.488};
        oval(prop+1,0xff6424,globe,{.256,.242,.261},0,.772,32);
        for(int i=-3;i<=3;++i) {
            const double r=.25*std::pow(1-std::pow(std::abs(i)*.26,2.59),.386);
            ring(prop+1,0xca3120,globe+V3{0,0,.068*i},r,.012,.946);
        }
        for(double s:{-1.,1.}) oval(prop+1,ink,globe+V3{0,0,.236*s},{.177,.164,.035},0,.53);
        sparkle(prop+1,globe+V3{0,-.248,0},.942,0xffeb69);
        stick(prop+1,sun,globe-V3{0,0,.257},globe-V3{0,0,.393},.024);
        for(int i=0;i<3;++i) {
            bead(prop+2+i,0xffcb48,{},.059);
            bead(prop+2+i,0xfffaad,{0,-.034,0},.04);
            for(double s:{-1.,1.})
                oval(prop+2+i,0x9ff2c7,{s*.053,0,.057},{.037,.025,.067},49*s);
        }
    }

    void bin() {
        constexpr RGB steel=0x93adbb, dark=0x44546d, light=0xc1dacb;
        const V3 top{0,-.764,fit.crown-.023};
        oval(skull,steel,top,{.44,.347,.092},0,.61,24);
        ring(skull,dark,top+V3{0,0,-.021},.422,.035,.778);
        tube(skull,dark,.034,14,[=](double t) {
            return top+V3{.119*std::cos(t*circle*.5),0,.081+.115*std::sin(t*circle*.5)};
        });
        for(double s : {-1.,1.}) bead(skull,light,top+V3{.25*s,-.111,.077},.033);
        const V3 c{0,-1.003,.32};
        oval(prop,steel,c,{.558,.326,.321},0,.461,32);
        for(int i=-3;i<=3;++i) {
            const auto at=c+V3{.131*i,-.326+.0045*i*i,-.012};
            oval(prop,dark,at,{.03,.019,.22},0,.711);
            oval(prop,light,at+V3{-.014,-.017,0},{.024,.014,.203},0,.711);
        }
        for(double s : {-1.,1.}) {
            oval(prop,dark,c+V3{0,0,s*.264},{.593,.359,.052},0,.53,24);
            oval(prop,light,c+V3{0,0,s*.264+ .021},{.604,.366,.031},0,.6,24);
            ring(prop,steel,c+V3{.594*s,0,.112},.089,.027,1.33);
        }
        // A white fish-bone emblem on an enamel blue plate.
        const V3 badge=c+V3{0,-.381,.033};
        oval(prop,0x266692,badge,{.283,.042,.153},0,.77,24);
        stick(prop,white,badge+V3{-.18,-.05,0},badge+V3{.196,-.05,0},.019);
        for(int j=-1;j<=1;++j)
            stick(prop,white,badge+V3{j*.061+.046,-.051,-.043},badge+V3{j*.061+.046,-.051,.042},.014);
        bead(prop,milk,badge+V3{-.127,-.05,0},.073);
        bead(prop,ink,badge+V3{-.138,-.119,.014},.018);
        for(double s:{-1.,1.})
            stick(prop,milk,badge+V3{.16,-.05,0},badge+V3{.20,-.05,s*.046},.019);
        for(int i=0;i<2;++i)
            sparkle(prop+i+1,{},i?.82:1.14,i?sky:sun);
    }
    void heist() {
        const V3 cap{0,-.747,fit.crown-.047};
        oval(skull,0x263456,cap,{.391,.312,.235},0,.74,24);
        ring(skull,0x465677,cap+V3{0,0,.012},.361,.066,.821);
        bead(skull,red,cap+V3{0,.018,.231},.094);
        oval(skull,0xe55343,cap+V3{.101,-.33,.035},{.081,.036,.061},0,.43);
        const V3 jar{0,-1.042,.212};
        oval(prop,0x397bb2,jar,{.383,.26,.209},0,.601,24);
        ring(prop,0x225782,jar+V3{0,0,.178},.294,.047,.84);
        ring(prop,milk,jar+V3{0,0,.204},.31,.026,.82);
        for(int i=-2;i<=2;++i)
            oval(prop,white,jar+V3{i*.122,-.256+.009*i*i,-.023},{.046,.03,.049});
        const auto cookie=[&](int j,V3 c,double scale) {
            oval(j,0xaf5925,c,V3{.267,.09,.267}*scale,0,.883,24);
            oval(j,0xffb650,c+V3{0,-.032,0}*scale,V3{.259,.081,.251}*scale,0,.843,24);
            for(int k=0;k<7;++k) {
                const double a=2.4*k,rad=.068*std::sqrt(k);
                auto bit=V3{rad*std::cos(a),-.106+.003*k,rad*std::sin(a)};
                oval(j,0x622b24,c+bit*scale,V3{.041,.024,.037}*scale,k*43.,.71,10);
            }
        };
        cookie(prop+1,{},1.);
        for(int i=0;i<3;++i) bead(prop+2+i,i==2?cocoa:0xffbb69,{},i==0?.05:.037,10);
    }
    void suds() {
        const V3 duck{-.089,-.827,fit.crown+.052};
        oval(skull,sun,duck,{.225,.156,.114});
        bead(skull,0xffda36,duck+V3{.073,-.077,.126},.125,18);
        oval(skull,0xf96823,duck+V3{.09,-.182,.111},{.103,.079,.041});
        for(double s:{-1.,1.}) bead(skull,ink,duck+V3{.074+s*.071,-.159,.17},.02);
        const V3 tub{0,-1.044,.179};
        oval(prop,0x4ebfee,tub,{.545,.309,.165},0,.61,28);
        ring(prop,0x2f85bf,tub-V3{0,0,.103},.483,.044,.607);
        oval(prop,0xd8fbff,tub+V3{0,0,.125},{.58,.34,.056},0,.6,28);
        oval(prop,0x65d0e4,tub+V3{0,0,.153},{.487,.259,.053},0,.65,24);
        for(int j=-4;j<=4;++j)
            bead(prop,j%2 ? white : 0xa3e9ff,tub+V3{.098*j,-.206+.006*j*j,.157},j%2 ? .089:.068);
        for(int i=0;i<4;++i) {
            const int j=prop+1+i;
            bead(j,i%2 ? 0x84dbff : 0xa4ecee,{},.136,18);
            bead(j,white,{-.055,-.098,.068},.037);
            bead(j,0xffc2ef,{.064,-.089,-.07},.031);
        }
    }
    void sleuth() {
        const V3 hat{0,-.791,fit.crown-.058};
        oval(skull,0x975132,hat,{.363,.334,.237},0,.71,24);
        for(double s:{-1.,1.}) {
            oval(skull,0xbb7440,hat+V3{0,.314*s,0},{.348,.222,.052},0,.76,24,-12*s);
            oval(skull,0x714024,hat+V3{.281*s,-.105,.114},{.065,.232,.138},s*22,.76);
            stick(skull,0xe7b572,hat+V3{.282*s,-.219,.078},hat+V3{.079*s,-.006,.241},.019);
        }
        bead(skull,0x3f2e2f,hat+V3{0,0,.231},.055);
        const V3 centre{-.492,-1.499,1.355};
        tube(prop,ink,.052,32,[=](double a) {
            return centre+V3{.271*std::cos(circle*a),0,.271*std::sin(circle*a)};
        },true);
        tube(prop,sun,.025,32,[=](double a) {
            return centre+V3{.278*std::cos(circle*a),-.047,.278*std::sin(circle*a)};
        },true);
        tube(prop,white,.024,8,[=](double t) {
            return centre+V3{.224*std::cos(1.84+.78*t),-.041,.224*std::sin(1.84+.78*t)};
        });
        stick(prop,ink,{-.492,-1.495,1.072},{-.492,-.944,.644},.056);
        stick(prop,honey,{-.492,-1.37,.977},{-.492,-1.263,.884},.069);
        // Follow the trail of tiny paw prints to a lost jewel.
        for(int i=0;i<3;++i) {
            bead(prop+1+i,0x634956,{},.079);
            for(int j=-1;j<=1;++j) bead(prop+1+i,0x634956,{.078*j,-.108+.032*j*j,0},.038);
        }
        oval(prop+4,0x06c5a2,{},{.144,.125,.165},45,.46,8);
        sparkle(prop+4,{-.072,-.09,.091},.667,white);
    }

    void cheer() {
        const V3 knot{0,-.923,fit.crown-.017};
        for (int j=0;j<2;++j) {
            const double s=j?-1.:1.;
            // Rolled ribbon loops, a second fold inside each, and a pair
            // of narrow tails over the crown. Only the loops flex.
            const V3 bow=knot+V3{.171*s,.024,.064};
            oval(prop+j,0xef344e,bow,{.175,.099,.121},s*-22,.75,24);
            oval(prop+j,0xb41246,bow+V3{-.009*s,-.065,.008},{.107,.047,.053},s*-22,.76);
            oval(prop+j,0xff7881,bow+V3{-.011*s,-.092,.028},{.104,.024,.017},s*-22,.78);
            oval(skull,0xe02246,knot+V3{.117*s,.007,-.065},{.066,.052,.136},s*-48,.47,16);
        }
        bead(skull,0xffbf38,knot+V3{0,-.05,0},.108);
        sparkle(skull,knot+V3{0,-.136,0},.62,milk);
    }

    void solo() {
        earphones(0x672bb7,sun);
        detail = true;
        const double x=fit.width+.12;
        if (pieces && pieces->head != fit.kind) {
            // A single ear mount anchors the boom when the headphones are off.
            oval(skull,ink,{fit.width,-.685,1.55},{.148,.108,.122});
            bead(skull,sun,{x,-.685,1.55},.045);
        }
        const V3 tip{.233,fit.tipY-.036,1.225};
        tube(skull,ink,.028,24,[=](double u){
            return V3{x-(x-tip.x)*u*u,-.685+(tip.y+.685)*std::sin(u*1.571),
                      1.55-.325*u-.091*std::sin(u*3.142)};
        });
        oval(skull,ink,tip,{.138,.096,.098},-12,.71);
        oval(skull,sun,tip+V3{.043,-.063,.014},{.021,.043,.081},-12,.74);
        bead(skull,white,tip+V3{-.049,-.084,.036},.018);
    }

    void diver() {
        const double h=fit.crown;
        const V3 center{0,-1.054,h-.089};
        ring(skull,0x007683,{0,-.672,h-.133},fit.width*.784,.056,.87);
        oval(skull,ink,center,{.469,.175,.192},0,.58,28,25);
        oval(skull,0x19bdc3,center+V3{0,-.039,.04},{.472,.161,.183},0,.63,28,25);
        for (double s:{-1.,1.}) {
            auto glass=center+V3{s*.189,-.126,.057};
            oval(skull,navy,glass,{.171,.089,.142},0,.61,20,25);
            oval(skull,0x4fe6ff,glass+V3{0,-.017,.021},{.143,.085,.12},0,.63,20,25);
            oval(skull,white,glass+V3{-.047,-.085,.062},{.021,.026,.067},28);
        }
        detail = true;
        const V3 end{fit.width-.014,-.73,h+.208};
        stick(skull,0x078791,end+V3{-.022,-.046,-.412},end,.045);
        stick(skull,honey,end+V3{0,0,-.036},end+V3{0,0,.058},.053);
        ring(skull,milk,end,.057,.012);
    }

    void spa() {
        const V3 top{0,-.729,fit.crown-.065};
        oval(skull,0x71cbbb,top,{.393,.342,.144},0,.72,28);
        ring(skull,0xb2f5dd,top+V3{0,0,.062},.329,.054,.867);
        // A folded seafoam towel and tangerine.
        oval(skull,0xedfff5,top+V3{-.117,-.136,.106},{.231,.125,.085},-16,.72,20);
        oval(skull,0xa6ecdf,top+V3{.116,-.102,.115},{.205,.153,.082},18,.73,20);
        detail = true;
        const V3 fruit=top+V3{0,0,pieces && pieces->head != fit.kind ? .178 : .279};
        oval(skull,0xff8c1d,fruit,{.188,.171,.157},0,.883,20);
        oval(skull,leaf,fruit+V3{.073,-.022,.166},{.118,.066,.035},-22,.83);
        bead(skull,0xffdf75,fruit+V3{-.086,-.123,.064},.033);
    }

    void disco() {
        earphones(0xf046ad,sky);
        detail = true;
        const V3 spring{0,-.705,fit.crown+.041};
        const auto orb=spring+V3{0,0,.238};
        tube(prop,sun,.019,43,[&](double u) {
            return spring+V3{.045*std::cos(3*circle*u),.045*std::sin(3*circle*u),.16*u};
        });
        bead(prop,plum,orb,.176,24);
        constexpr RGB glass[]={0x45dfe9,0x9474fa,0xff83c0,0xedf9ff,0x477fd8};
        for (int row=-1;row<=1;++row) {
            const double z=.086*row, radius=std::sqrt(.172*.172-z*z);
            for (int j=0;j<10;++j) {
                const double a=(j+.21*row)*circle/10;
                bead(prop,glass[(j+row+5)%5],orb+V3{radius*std::cos(a),radius*std::sin(a),z},.046,8);
            }
        }
        sparkle(prop,orb+V3{-.104,-.147,.067},.586,white);
    }

    void twist() {
        const auto at=V3{0,-.845,fit.crown+.062};
        // One continuous dough strand. The crossing has a real front
        // and back so it still reads as a knot from a three-quarter view.
        const auto line=[&](double t){
            const double a=circle*t;
            return at+V3{.258*std::sin(a)+.134*std::sin(2*a),
                         .056*std::sin(3*a),.139*std::cos(2*a)-.071*std::cos(a)+.054};
        };
        tube(skull,0xad4616,.079,84,line,true,12);
        tube(skull,0xf99622,.064,84,[&](double t){return line(t)+V3{0,-.024,.018};},true,12);
        for(double u:{.016,.093,.143,.232,.364,.412,.505,.612,.71,.787,.94})
            oval(skull,milk,line(u)+V3{0,-.084,.018},{.021,.021,.025},u*128,.49,10);
    }

    #include "GroveKit.inc"

    void sew() {
        if (fit.kind>=SCFlourishScholar && fit.kind<SCFlourishCount) { groveKit(); return; }
        switch (fit.kind) {
        case SCFlourishGnarp: visitors(false); break;
        case SCFlourishKeys: keys(); break;
        case SCFlourishBanana: banana(); break;
        case SCFlourishToast: toast(); break;
        case SCFlourishGeeble: visitors(true); break;
        case SCFlourishWow: wow(); break;
        case SCFlourishFetch: fetch(); break;
        case SCFlourishSnoop: snoop(); break;
        case SCFlourishBongo: drums(); break;
        case SCFlourishHuh: huh(); break;
        case SCFlourishSip: sip(); break;
        case SCFlourishBonk: bonk(); break;
        case SCFlourishSong: song(); break;
        case SCFlourishDive: dive(); break;
        case SCFlourishPhone: phone(); break;
        case SCFlourishLeaves: leaves(); break;
        case SCFlourishStack: stack(); break;
        case SCFlourishCarrot: crunch(); break;
        case SCFlourishMagic: magic(); break;
        case SCFlourishMoon: moon(); break;
        case SCFlourishBamboo: buffet(); break;
        case SCFlourishBee: fierce(); break;
        case SCFlourishSushi: sushi(); break;
        case SCFlourishLantern: lantern(); break;
        case SCFlourishBin: bin(); break;
        case SCFlourishCookie: heist(); break;
        case SCFlourishSplash: suds(); break;
        case SCFlourishSleuth: sleuth(); break;
        case SCFlourishCheer: cheer(); break;
        case SCFlourishSolo: solo(); break;
        case SCFlourishDiver: diver(); break;
        case SCFlourishSpa: spa(); break;
        case SCFlourishDisco: disco(); break;
        case SCFlourishTwist: twist(); break;
        }
    }
};

// Compose local prop motion with a joint's rest-to-pose matrix. The rest
// vertices stay resident in the GPU. No skin writes affect the live solver.
void bind(SCPortrait &p, int joint, int parent, V3 pivot, V3 translation,
          V3 angles = {}, double scale = 1) {
    auto *at = p.skin[joint];
    const M3 q = matrix(turnBy(angles.x,angles.y,angles.z));
    const V3 offset = pivot + translation - (q*pivot)*scale;
    for (int i = 0; i < 3; ++i) {
        const auto *row = p.skin[parent]+4*i;
        const V3 axis{row[0],row[1],row[2]};
        at[i*4] = float(dot(axis,q.x)*scale);
        at[i*4+1] = float(dot(axis,q.y)*scale);
        at[i*4+2] = float(dot(axis,q.z)*scale);
        at[i*4+3] = float(dot(axis,offset)+row[3]);
    }
}
} // namespace

int32_t sc_meme_species(int32_t kind) { return shadow::memeSpecies(kind); }

const char *sc_set_piece_name(int32_t kind, int32_t slot) {
    // Rows follow the stable IDs in SCFlourish. An action is available for
    // every row, including those which use no physical props at all.
    static constexpr const char *items[][5] = {
        {"Alien antennae", "Comet jewel", nullptr, "Violet pajamas", nullptr},
        {"Blue headphones", nullptr, nullptr, "Lagoon knit", nullptr},
        {"Banana peel", nullptr, nullptr, "Yellow raincoat", nullptr},
        {"Butter toast", nullptr, nullptr, nullptr, nullptr},
        {"Orbit antennae", nullptr, "Flying saucer", nullptr, "Star collar"},
        {"Wow badge", nullptr, nullptr, nullptr, "Dotted bandana"},
        {"Sport headband", nullptr, nullptr, "Blue varsity", nullptr},
        {"Snack cap", nullptr, "Snack tin", nullptr, "Red bandana"},
        {"Teal headphones", nullptr, nullptr, "Teal varsity", nullptr},
        {"Question mark", nullptr, nullptr, nullptr, "Violet bow"},
        {"Tea leaves", nullptr, nullptr, "Jade argyle", nullptr},
        {"Buzzer", nullptr, nullptr, nullptr, "Chevron bandana"},
        {"Studio headphones", nullptr, nullptr, "Plum tuxedo", "Pink bow"},
        {"Ski cap", nullptr, nullptr, "Snow sweater", "Ice scarf"},
        {nullptr, nullptr, "Camera bag", "Explorer coat", nullptr},
        {"Maple leaf", nullptr, nullptr, nullptr, "Plaid scarf"},
        {"Pancake stack", nullptr, nullptr, "Red gingham", nullptr},
        {"Carrot pin", nullptr, nullptr, "Denim overalls", nullptr},
        {"Star bow", nullptr, nullptr, "Black tuxedo", "Crimson bow"},
        {"Crescent pin", nullptr, nullptr, "Moon pajamas", nullptr},
        {"Bamboo sprig", nullptr, nullptr, "Pine overalls"},
        {"Sunflower", nullptr, nullptr, "Bee sweater"},
        {"Sushi tray", nullptr, nullptr, "Blue gingham"},
        {"Peach blossom", nullptr, nullptr, "Night pajamas"},
        {"Bin lid", nullptr, nullptr, "Blue raincoat"},
        {"Pom-pom hat", nullptr, nullptr, "Midnight knit"},
        {"Rubber duck", nullptr, nullptr, "Blue sailor"},
        {"Detective cap", nullptr, nullptr, "Trail jacket"},
        {"Ribbon bow", nullptr, nullptr, "Red varsity"},
        {"Violet headphones", "Boom mic", nullptr, "Equalizer jacket"},
        {"Dive goggles", "Snorkel", nullptr, "Teal sailor"},
        {"Spa towel", "Tangerine", nullptr, "Mint sweater"},
        {"Pink headphones", "Disco ball", nullptr, "Comet jacket"},
        {"Pretzel knot", nullptr, nullptr, nullptr, "Plaid bandana"},
        {"Mortarboard", nullptr, nullptr, "Midnight blazer", "Harvest bow"},
        {"Trail hat", nullptr, nullptr, "Camp uniform", "Scout neckerchief"},
        {"Toasted marshmallow", nullptr, nullptr, "Ember knit", "Blue check scarf"},
        {"Daisy chain", nullptr, nullptr, "Daisy vest", nullptr},
        {"Ringmaster hat", nullptr, nullptr, "Scarlet tuxedo", "Satin bow"},
        {"Ace of hearts", nullptr, nullptr, "Illusionist suit", "Silk bow"},
        {"Captain cap", nullptr, nullptr, "Navy sailor", nullptr},
        {"Hibiscus pair", nullptr, nullptr, "Beach flowers", nullptr},
        {"Acorn cap", nullptr, nullptr, "Oak overalls", "Berry kerchief"},
        {"Racing visor", nullptr, "Pennant bag", "Relay jacket", nullptr},
        {"Sheriff hat", nullptr, nullptr, "Desert jacket", "Crimson kerchief"},
        {"Rose fascinator", nullptr, nullptr, "Garden coat", nullptr},
        {"Buttercup beret", nullptr, "Picnic basket", "Forest apron", nullptr},
        {"Checkered cap", nullptr, nullptr, "Track jersey", nullptr},
        {"Popcorn carton", nullptr, nullptr, "Cinema stripes", nullptr},
        {"Parade shako", nullptr, nullptr, "Marching uniform", "Gold bow"},
        {"Eclipse halo", nullptr, nullptr, "Night sky", "Sapphire scarf"},
        {"Compass cap", nullptr, "Hiking roll", "Pine parka", nullptr},
        {"Honeycomb hat", nullptr, nullptr, "Apiary sweater", nullptr},
        {"Knitted cap", nullptr, nullptr, "Fireside knit", "Juniper scarf"},
    };
    static_assert(std::size(items) == SCFlourishCount - SCFlourishGnarp);
    if (kind < SCFlourishGnarp || kind >= SCFlourishCount || slot < SCSetHead || slot > SCSetNeck)
        return nullptr;
    return items[kind-SCFlourishGnarp][slot];
}

SCSetParts sc_set_all(int32_t kind) {
    auto pick = [kind](int slot) {return sc_set_piece_name(kind,slot) ? kind : 0;};
    return {pick(SCSetHead),pick(SCSetDetail),pick(SCSetBack),pick(SCSetClothes),pick(SCSetNeck)};
}

int sc_set_valid(SCSetParts s, int32_t family) {
    if (family < 0 || family >= SCSpeciesCount) return 0;
    const int slots[] = {s.head,s.detail,s.back,s.clothes,s.neck};
    for (int i=0; i<=SCSetNeck; ++i) {
        const int kind = slots[i];
        if (kind && (!sc_set_piece_name(kind,i) || sc_meme_species(kind) != family)) return 0;
    }
    return 1;
}

int32_t sc_set_complete(SCSetParts s) {
    // Every set includes either a head piece or a back piece. If both
    // independent sets fit, the one on the head is the greeting.
    const int first = s.head ? s.head : s.back;
    if (!first || !sc_set_valid(s, sc_meme_species(first))) return SCFlourishNone;
    for (const int kind : {s.head,s.back}) {
        if (!kind) continue;
        const auto need = sc_set_all(kind);
        if ((!need.head || need.head == s.head) && (!need.detail || need.detail == s.detail)
            && (!need.back || need.back == s.back) && (!need.clothes || need.clothes == s.clothes)
            && (!need.neck || need.neck == s.neck))
            return kind;
    }
    return SCFlourishNone;
}

// All five accessory rows belong to the selected performance. A ribbon or
// badge from a different set needs its *rest* transform, not the motion of
// the drum or spoon that happens to use the same row. Bake it once at fit
// time, keeping the resulting vertices attached to the moving skull.
static void pinToHead(SCMemeKit &kit, size_t first, SCMemeFit fit) {
    SCPortrait idle{};
    idle.boneCount = 48;
    for (int j = 0; j < 48; ++j)
        idle.skin[j][0] = idle.skin[j][5] = idle.skin[j][10] = 1;
    sc_meme_pose(fit, &idle);
    for (size_t i = first; i < kit.vertices.size(); ++i) {
        auto &v = kit.vertices[i];
        if (v.bones[0] < prop) continue;
        const auto *m = idle.skin[v.bones[0]];
        const auto apply = [m](const float *at, bool point) {
            auto row = [&](int j) {
                return m[j]*at[0] + m[j+1]*at[1] + m[j+2]*at[2] + (point ? m[j+3] : 0.f);
            };
            return V3{row(0),row(4),row(8)};
        };
        const auto p = apply(v.position, true), n = normalized(apply(v.normal, false));
        v.position[0] = float(p.x); v.position[1] = float(p.y); v.position[2] = float(p.z);
        v.normal[0] = float(n.x); v.normal[1] = float(n.y); v.normal[2] = float(n.z);
        v.bones[0] = skull;
    }
}

static SCMemeKit *assemble(const SCModel *m, int32_t kind, const SCVertex *v, int32_t count,
                           const SCSetParts *pieces, SCMemeMesh *out) {
    if (!out) return nullptr;
    *out = {};
    if (!m || !memeSeconds(kind) || !fitsSpecies(m, kind) || !v || m->mesh.vertexCount != count ||
        m->mesh.boneCount != 48 || m->mesh.partCount < 3)
        return nullptr;
    SCMemeFit fit{kind,0,0,0,0};
    for (int part : {0,2}) {
        const auto &cut = m->mesh.parts[part];
        for (unsigned i = 0; i < cut.count; ++i) {
            const auto &x = v[m->mesh.indices[cut.first+i]];
            const auto *p = x.position;
            if (part == 0) {
                if (std::abs(p[0]) < .12 && std::abs(p[1]-.35) < .22)
                    fit.back = std::max(fit.back,p[2]);
            } else {
                if (x.bones[0] == skull && std::abs(p[0]) < .098 && std::abs(p[1]+.71) < .118)
                    fit.crown = std::max(fit.crown,p[2]);
                if (p[2] > 1.4 && p[2] < 1.9 && x.bones[0] == skull)
                    fit.width = std::max(fit.width,std::abs(p[0]));
                if (p[2] < 1.33 && std::abs(p[0]) < .07)
                    fit.tipY = std::min(fit.tipY,p[1]);
            }
        }
    }
    if (!(fit.crown > 1.65f && fit.width > .46f && fit.back > .89f && fit.tipY < -1.07f))
        return nullptr;
    auto kit = std::make_unique<SCMemeKit>();
    if (!pieces) {
        Tailor{*kit,fit}.sew();
    } else {
        // Fit and upload one mesh, independent of how many sets were used.
        // Preserve the vertex order of the original kit for a matching set.
        const int action = sc_set_complete(*pieces);
        const int sources[] = {kind, pieces->head, pieces->detail, pieces->back};
        for (auto it = std::begin(sources); it != std::end(sources); ++it) {
            if (!*it || std::find(std::begin(sources),it,*it) != it) continue;
            auto source = fit;
            source.kind = *it;
            const auto first = kit->vertices.size();
            Tailor{*kit,source,pieces,action}.sew();
            if (*it != action) pinToHead(*kit,first,source);
        }
        if (kit->indices.empty()) return nullptr;
        fit.kind = action;
    }
    out->fit = fit;
    out->vertexCount = int(kit->vertices.size());
    out->indexCount = int(kit->indices.size());
    out->vertices = kit->vertices.data();
    out->indices = kit->indices.data();
    return kit.release();
}
SCMemeKit *sc_meme_make(const SCModel *m, int32_t kind, const SCVertex *v, int32_t count, SCMemeMesh *out) {
    return assemble(m,kind,v,count,nullptr,out);
}

SCMemeKit *sc_set_make(const SCModel *m, SCSetParts s, const SCVertex *v, int32_t count, SCMemeMesh *out) {
    if (!out) return nullptr;
    *out = {};
    if (!m || !sc_set_valid(s,m->species)) return nullptr;
    const int action = sc_set_complete(s);
    const int owner = action ? action : s.head ? s.head : s.detail ? s.detail : s.back;
    return owner ? assemble(m,owner,v,count,&s,out) : nullptr;
}
void sc_meme_free(SCMemeKit *kit) { delete kit; }

float sc_meme_pose(SCMemeFit f, SCPortrait *p) {
    if (!p || p->boneCount < 48 || !memeSeconds(f.kind)) return 0;
    const double t = p->reaction == f.kind ? std::clamp(double(p->reactionPhase),0.,1.) : 0.;
    const auto pulse = [&](double a, double b, double c) { return meme_detail::arc(t,a,b,c); };
    const auto linger = [&](double a, double b, double c, double d) { return meme_detail::beat(t,a,b,c,d); };
    constexpr double tiny = .00001;
    switch (f.kind) {
    case SCFlourishCheer: {
        double hop=0,lag=0;
        for(int j=0;j<5;++j) {
            const double at=.28+.12*j;
            hop+=pulse(at-.052,at,at+.054);
            lag+=pulse(at+.016,at+.061,at+.122);
        }
        for (int j=0;j<2;++j) {
            const double s=j?-1.:1.;
            bind(*p,prop+j,skull,{0,-.923,f.crown-.017},{},{0,s*(13*hop-9*lag),0},1.);
        }
        break;
    }
    case SCFlourishDisco: {
        const double hit=linger(.092,.213,.753,.914);
        const double swing=std::sin(6*circle*t)*hit;
        bind(*p,prop,skull,{0,-.705,f.crown+.041},{},{4*swing,25*swing,15*hit},1.);
        break;
    }
    case SCFlourishBamboo: {
        const double grip=meme_detail::lift(f.kind,t,true);
        const double bite=meme_detail::snap(t);
        const double tug=pulse(.443,.521,.624);
        const double split=detail::eased(.426,.51,t);
        for(int i=0;i<2;++i) {
            const double s=i ? -1. : 1.;
            const V3 gripAt{.306*s,-1.176,.65};
            bind(*p,prop+i,0,gripAt,{s*(.092*tug+.061*split),-.05*bite,.162*bite-.046*tug},
                 {0, s*(5*bite+13*tug+7*split),0},std::max(tiny,grip*(1-.23*split)));
        }
        for(int i=0;i<3;++i) {
            const double u=std::clamp((t-.427-.022*i)/.319,0.,1.);
            const double s=i==1?-1.:1.;
            bind(*p,prop+2+i,0,{}, {s*(.071+.427*u),-1.24-.154*u,.794+.297*std::sin(3.71*u)-.517*u},
                 {0,s*354*u,31*u},std::max(tiny,std::sin(.5*circle*u)));
        }
        break;
    }
    case SCFlourishBee: {
        const double show=linger(.022,.117,.667,.834);
        const double fly=detail::eased(.123,.653,t);
        const double buzz=std::sin(circle*4.2*t);
        const double flap=std::sin(circle*19*t);
        const V3 bee{1.181-.29*fly+.243*std::cos(t*circle*1.44),-.986-.28*fly,1.361+.85*fly+.129*buzz};
        for(int i=0;i<3;++i) {
            const V3 base{0,0,i?.096:0.};
            bind(*p,prop+i,0,base,bee,{i ? (i==1?1.:-1.)*(31+29*flap) : 0.,12*buzz,-17.},
                 std::max(tiny,show));
        }
        break;
    }
    case SCFlourishSushi: {
        const double air=meme_detail::toss(t);
        const double turn=detail::eased(.293,.63,t);
        const double bounce=pulse(.64,.736,.842);
        const V3 at{0,-.75,f.crown+.132};
        bind(*p,prop,skull,at,{.24*air,0,.373*air+.084*bounce},
             {0,360*turn+6*bounce,0});
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            bind(*p,prop+1+i,skull,{},at+V3{s*(.34+.203*air),-.08,.183*air+.102*i},
                 {0,s*100*turn,0},std::max(tiny,air+.64*bounce));
        }
        break;
    }
    case SCFlourishLantern: {
        const double show=meme_detail::lift(f.kind,t,true);
        const double lean=meme_detail::swing(t);
        const double trail=meme_detail::swing(t-.092);
        const V3 pivot{0,-1.112,.885};
        bind(*p,prop,0,pivot,{.133*lean,0,0},{0,-9*lean,0},std::max(tiny,show));
        bind(*p,prop+1,0,pivot,{.133*lean,0,0},{0,-27*trail,0},std::max(tiny,show));
        for(int i=0;i<3;++i) {
            const double a=t*circle*1.27+i*2.094;
            const double u=linger(.134+.059*i,.251+.059*i,.72+.038*i,.886+.033*i);
            const double glow=.85+.26*std::sin(7*a);
            bind(*p,prop+2+i,0,{}, {1.084*std::cos(a),-.772+.671*std::sin(a),.438+u*(1.206+.55*std::sin(a*2.))},
                 {0,41*std::cos(a),0},std::max(tiny,u*glow));
        }
        break;
    }
    case SCFlourishBin: {
        const double rim=linger(.017,.186,.811,.943);
        const double rattle=meme_detail::hide(t)*std::sin(6.2*circle*t);
        bind(*p,prop,0,{0,-1.003,0},{.025*rattle,0,0},{0,1.84*rattle,0},std::max(tiny,rim));
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double glint=pulse(.369+i*.097,.522+i*.097,.673+i*.097);
            bind(*p,prop+i+1,0,{}, {s*(.57+.248*glint),-1.24,.631+.331*glint},
                 {0,s*37*glint,0},std::max(tiny,glint));
        }
        break;
    }
    case SCFlourishCookie: {
        const double show=linger(.043,.218,.531,.693);
        const double scoop=linger(.199,.343,.683,.791);
        const double grab=meme_detail::snatch(t);
        const double eat=pulse(.591,.668,.746);
        const double jump=pulse(.203,.376,.519);
        bind(*p,prop,0,{0,-1.042,0},{},{0,4*jump,0},std::max(tiny,show));
        bind(*p,prop+1,0,{}, {-.296*jump,-1.163-.161*eat,.273+.39*grab+.618*jump+.143*eat},
             {7*jump,130*jump+13*eat,18*jump},std::max(tiny,scoop*(1-.28*eat)));
        for(int i=0;i<3;++i) {
            const double u=std::clamp((t-.626-.012*i)/.216,0.,1.);
            bind(*p,prop+2+i,0,{}, {(.159+.352*u)*(i==1?-1:1),-1.37+.089*i,.849-.694*u*u+.114*std::sin(5*u)},
                 {0,256*u,0},std::max(tiny,std::sin(.5*circle*u)));
        }
        break;
    }
    case SCFlourishSplash: {
        const double show=linger(.014,.141,.788,.938);
        const double wobble=meme_detail::wash(0,t)-meme_detail::wash(1,t);
        bind(*p,prop,0,{0,-1.044,0},{.019*wobble,0,0},{0,1.4*wobble,0},std::max(tiny,show));
        constexpr double strike[]={.225,.317,.515,.622};
        for(int i=0;i<4;++i) {
            const double u=std::clamp((t-strike[i])/(i?.328:.407),0.,1.);
            const double s=i%2 ? -1.:1.;
            bind(*p,prop+1+i,0,{}, {s*(.283+.633*u+.155*std::sin(3.24*u)),-1.111,.417+u*(i%2?1.21:1.672)},
                 {0,-14*u,0},std::max(tiny,detail::eased(0,.155,u)*(1-detail::eased(.847,1,u))*(.716+.41*u)));
        }
        break;
    }
    case SCFlourishSleuth: {
        const double show=meme_detail::lift(f.kind,t,true);
        const double search=meme_detail::inspect(t);
        const double lower=linger(.101,.234,.562,.741);
        const double find=pulse(.529,.679,.829);
        bind(*p,prop,0,{-.492,-.955,.738},{.083*search,0,-.182*lower+.096*find},
             {9*lower,13*search,6*search},std::max(tiny,show));
        for(int i=0;i<3;++i) {
            const double on=linger(.125+.107*i,.209+.107*i,.593+.033*i,.763+.037*i);
            bind(*p,prop+1+i,0,{}, {.53-.411*i,-1.27-.165*(i%2),.082},
                 {56,13.,17.-9*i},std::max(tiny,on));
        }
        const double shine=linger(.449,.629,.797,.907);
        bind(*p,prop+4,0,{}, {-.612,-1.351,.088+shine*(.491+.241*find)},
             {0,74*shine,0},std::max(tiny,shine));
        break;
    }
    case SCFlourishBongo: {
        const double show=linger(.037,.159,.866,.978);
        bind(*p,prop,0,{0,-.98,.11},{},{},std::max(tiny,show));
        for(int i=0;i<2;++i) {
            const double tap=meme_detail::drum(i,t);
            bind(*p,prop+1+i,0,{0,-.98,.11},{0,0,-.021*tap},{},std::max(tiny,show));
        }
        break;
    }
    case SCFlourishHuh: {
        const double look=linger(.347,.469,.694,.885);
        const double snap=pulse(.424,.51,.612);
        bind(*p,prop,skull,{0,-.793,f.crown+.105},{0,0,.04*look+.027*snap},
             {0,-11-19*look+17*snap,0},.76+.305*look);
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double ask=linger(.362+.049*i,.48+.042*i,.641,.765);
            bind(*p,prop+1+i,skull,{s*.846,-.928,1.942},{s*.046*ask,0,.111*ask},{0,-8*s*snap,0},std::max(tiny,ask));
        }
        break;
    }
    case SCFlourishSip: {
        const double lift=linger(.241,.405,.54,.682);
        const double cup=linger(.068,.206,.81,.946);
        const double sip=pulse(.343,.437,.518)+.63*pulse(.478,.539,.606);
        const V3 base{0,-1.217,.586};
        const V3 at{0,(-.168+.41*(f.tipY+1.43))*lift,.251*lift+.03*sip};
        bind(*p,prop,0,base,at,{-16*lift-6*sip,0,0},std::max(tiny,cup));
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            const double heat=linger(.082+.043*i,.189+.051*i,.768,.941);
            const double sway=std::sin(t*circle*5.19+i*1.92);
            bind(*p,prop+1+i,0,{.936*s,-.721,.017},{},{0,7*sway+4*s,0},std::max(tiny,heat*(.997+.139*sway)));
            const double steam=linger(.142+.041*i,.248,.302,.406)+linger(.584+.068*i,.705,.756,.846);
            bind(*p,prop+3+i,0,base,at+V3{.042*sway,-.142,.073*sway},{0,9*sway,0},std::max(tiny,steam));
        }
        break;
    }
    case SCFlourishBonk: {
        const double hit=meme_detail::mallet(t);
        const double ready=linger(.026,.164,.707,.904);
        const double rattle=std::sin(7.5*circle*(t-.381))*(pulse(.377,.45,.53)+pulse(.646,.728,.839));
        const V3 h{0,-.719,f.crown+.401};
        bind(*p,prop,skull,h-V3{0,0,.278},{0,0,-.082*hit+.018*rattle},{0,7*rattle,0},1-.17*hit);
        bind(*p,prop+1,skull,h,{.193*(1-hit),0,.295-.448*hit},{0,24*(1-hit),-7*hit},std::max(tiny,ready));
        break;
    }
    case SCFlourishSong: {
        const double stage=linger(.012,.167,.839,.98);
        const double riff=pulse(.132,.244,.355)+pulse(.319,.393,.465)+pulse(.449,.525,.602)+linger(.6,.682,.753,.853);
        const V3 at{.435,-1.39,1.058};
        bind(*p,prop,0,at,{},{},std::max(tiny,stage));
        bind(*p,prop+1,0,at,{},{16,13*riff,-17},std::max(tiny,stage));
        for(int i=0;i<3;++i) {
            const double age=(t-(i==2?.645:.184+.221*i))/.247;
            const double k=std::clamp(age,0.,1.), s=i==1?-1.:1.;
            const double show=meme_detail::beat(age,0,.22,.731,1.);
            bind(*p,prop+2+i,0,{},{s*(.612+.55*k),-.968,1.211+1.1*k},{0,s*(27-48*k),0},std::max(tiny,show));
        }
        break;
    }
    case SCFlourishDive: {
        const double snow=linger(.044,.19,.762,.956);
        const double compress=pulse(.359,.448,.6);
        bind(*p,prop,0,{0,-1.17,0},{0,0,-.018*compress},{},std::max(tiny,snow*(1-.054*compress)));
        for(int i=0;i<4;++i) {
            const double s=i%2?-1.:1.;
            const double a=(t-.374-.037*i)/.36;
            const double u=std::clamp(a,0.,1.);
            const double up=std::sin(.5*circle*u);
            const double spread=.31+.863*u;
            bind(*p,prop+1+i,0,{},{s*spread,-1.23-.229*u,.324+(1.34-.201*i)*up},{},std::max(tiny,up));
        }
        break;
    }
    case SCFlourishPhone: {
        const V3 at{0,-1.12,.641};
        const double up=linger(.056,.28,.724,.926);
        const double pose=linger(.284,.461,.586,.692);
        const double click=pulse(.518,.609,.673);
        const V3 drift{-.1+.107*pose,-.121*pose,-.386*(1-up)+.067*pose-.03*click};
        bind(*p,prop,0,at,drift,{-.21*pose,-13+12*pose,4*click},std::max(tiny,up));
        bind(*p,prop+1,0,at+V3{-.188,-.135,.142},drift+V3{-.063*click,-.132*click,.113*click},{0,9*click,0},
             std::max(tiny,pulse(.572,.601,.665)));
        break;
    }
    case SCFlourishLeaves: {
        for(int i=0;i<5;++i) {
            const double s=i%2?-1.:1.;
            const double age=(t-.062-.059*i)/.66;
            const double u=std::clamp(age,0.,1.);
            const double tumble=std::sin(circle*(u*1.617+i*.33));
            const double drift=s*(.281+.517*u)+.413*tumble;
            const double size=meme_detail::beat(age,0,.177,.684,1.);
            bind(*p,prop+i,0,{},{drift,-1.464-.104*tumble,.176+1.86*std::sin(.5*circle*u)},
                 {23*tumble, s*(300*u-60), 39*tumble},std::max(tiny,size));
        }
        break;
    }
    case SCFlourishStack: {
        const V3 at{0,-.782,f.crown+.238};
        const double air=pulse(.354,.47,.595);
        const double flip=detail::eased(.352,.601,t);
        const double bump=pulse(.572,.643,.734);
        bind(*p,prop,skull,at,{-.118*air,0,.347*air+.039*bump},{0,-360*flip,0});
        bind(*p,prop+1,skull,at+V3{.01,-.036,.122},{.197*air,0,.482*air+.142*bump},{0,360*flip+23*bump,0});
        break;
    }
    case SCFlourishCarrot: {
        const V3 at{0,-1.199,.73};
        const double up=linger(.041,.184,.721,.888);
        const double bite=meme_detail::bite(t);
        double size=1.;
        for(double when : {.278,.445,.612}) size-=.222*detail::eased(when-.022,when+.042,t);
        bind(*p,prop,0,at,{0,-.074-.064*bite,.055-.082*bite+.166*(1-size)},
             {149-7*bite,-31+18*bite,-9},std::max(tiny,size*up));
        for(int i=0;i<3;++i) {
            const double u=std::clamp((t-.27-.167*i)/.149,0.,1.), s=i==1?-1.:1.;
            const double k=std::sin(u*circle*.5);
            bind(*p,prop+1+i,0,{},{s*(.072+.294*u),-1.221,.941-.66*u+.189*k},{},std::max(tiny,k));
        }
        break;
    }
    case SCFlourishMagic: {
        const double out=linger(.039,.198,.547,.698);
        bind(*p,prop,0,{0,-.688,0},{},{0,0,3*std::sin(4*circle*t)},std::max(tiny,out));
        for(int i=0;i<4;++i) {
            const double s=i%2?-1.:1.;
            const double u=std::clamp((t-.31-.049*i)/.334,0.,1.);
            const double k=std::sin(.5*circle*u);
            bind(*p,prop+1+i,0,{},{s*(.69+.528*u),-.874,.617+1.537*k-.267*(i/2)},
                 {0,167*s*u,0},std::max(tiny,k));
        }
        break;
    }
    case SCFlourishMoon: {
        const V3 c{0,-.982,.165};
        const double up=linger(.031,.141,.812,.962);
        const double down=meme_detail::clap(t);
        const double bounce=.3*pulse(.284,.357,.471)+.4*pulse(.484,.546,.668)+pulse(.686,.809,.911);
        bind(*p,prop,0,c,{},{},std::max(tiny,up));
        const V3 dough=c+V3{0,0,.206};
        bind(*p,prop+1,0,dough,{.037*bounce,-.435*bounce,.712*bounce-.065*down},{0,13*bounce,0},std::max(tiny,up*(1-.21*down)));
        for(int i=0;i<2;++i) {
            const double s=i?-1.:1.;
            bind(*p,prop+2+i,0,{},{s*(.387+.166*bounce),-1.25,.432+.531*bounce},{0,42*s*bounce,0},std::max(tiny,bounce));
        }
        break;
    }
    case SCFlourishGnarp:
    case SCFlourishGeeble: {
        const double go = linger(.006,.155,.789,.993);
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double tilt = std::sin(circle*(t*3.63+i*.156))*go;
            const double flare = pulse(.296,.39,.489)+pulse(.517,.59,.686);
            bind(*p,prop+i,skull,{.15*s,-.824,f.crown-.083},{},
                 {14*tilt,s*(11*tilt+14*flare),8*tilt});
        }
        break;
    }
    case SCFlourishKeys: {
        const double a = linger(.065,.149,.899,.963);
        for (int i = 0; i < 3; ++i) {
            const double press = i == 0 ? 0 : memeKey(2-i,t);
            bind(*p,prop+i,0,{0,-1.11,.07},{0,0,-.037*press}, {}, std::max(tiny,a));
        }
        break;
    }
    case SCFlourishBanana:
        for (int i = 0; i < 2; ++i) {
            const double s = i ? -1 : 1;
            const double wave = std::sin(circle*(4.1*t+i*.176))*linger(.05,.19,.83,.97);
            bind(*p,prop+i,skull,{s*.15,-.855,f.crown-.035},{},{5*wave,13*s*wave,0});
            const double fall = detail::eased(.211+.056*i,.603+.051*i,t);
            const double tear = linger(.092+.05*i,.28+.023*i,.526+.051*i,.654+.039*i);
            bind(*p,prop+2+i,skull,{s*.343,-1.244,1.252},{s*.065*fall,0,.03-.41*fall},
                 {0,s*8*wave,0}, std::max(tiny,tear));
        }
        break;
    case SCFlourishToast: {
        const double lift = pulse(.427,.590,.742)+.41*pulse(.699,.792,.901);
        bind(*p,prop,skull,{.222,-.887,2.183},{-.202*lift,0,.242*lift},{0,36*lift,0});
        break;
    }
    case SCFlourishWow: {
        const double spring = linger(.228,.433,.807,.938)+.24*pulse(.388,.455,.55);
        bind(*p,prop,skull,{0,-.856,f.crown+.12},{0,-.07*spring,.28*spring},
             {0,-8-7*spring,0},.724+.278*spring);
        break;
    }
    case SCFlourishFetch: {
        const double pick = linger(.031,.158,.873,.984);
        const double longMuzzle = detail::eased(-1.54,-1.73,f.tipY);
        bind(*p,prop,skull,{0,f.tipY-.132,1.115},{0,.079*longMuzzle,-.034*(1-pick)},
             {39*pick,0,0}, std::max(tiny,pick*(1-.22*longMuzzle)));
        break;
    }
    case SCFlourishSnoop: {
        const double stretch = linger(.234,.473,.637,.789);
        const double sniff = pulse(.467,.522,.568)+.823*pulse(.574,.632,.696);
        // Even the dachshund's longer nose has to fit its original tile.
        const double extra = std::clamp(1.91 + f.tipY, .093, .488) * (stretch-.117*sniff);
        const double chip = linger(.633,.739,.856,.968);
        bind(*p,prop,skull,{0,f.tipY-.012,1.435},{0,-extra,.061*pulse(.69,.812,.913)},
             {0,17*chip,0},std::max(tiny,chip));
        return float(extra);
    }
    }
    return 0;
}
