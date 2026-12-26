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

    void sew() {
        switch (fit.kind) {
        case SCFlourishGnarp: visitors(false); break;
        case SCFlourishKeys: keys(); break;
        case SCFlourishBanana: banana(); break;
        case SCFlourishToast: toast(); break;
        case SCFlourishGeeble: visitors(true); break;
        case SCFlourishWow: wow(); break;
        case SCFlourishFetch: fetch(); break;
        case SCFlourishSnoop: snoop(); break;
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

SCMemeKit *sc_meme_make(const SCModel *m, int32_t kind, const SCVertex *v, int32_t count, SCMemeMesh *out) {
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
    Tailor{*kit,fit}.sew();
    out->fit = fit;
    out->vertexCount = int(kit->vertices.size());
    out->indexCount = int(kit->indices.size());
    out->vertices = kit->vertices.data();
    out->indices = kit->indices.data();
    return kit.release();
}
void sc_meme_free(SCMemeKit *kit) { delete kit; }

float sc_meme_pose(SCMemeFit f, SCPortrait *p) {
    if (!p || p->boneCount < 48 || !memeSeconds(f.kind)) return 0;
    const double t = p->reaction == f.kind ? std::clamp(double(p->reactionPhase),0.,1.) : 0.;
    const auto pulse = [&](double a, double b, double c) { return meme_detail::arc(t,a,b,c); };
    const auto linger = [&](double a, double b, double c, double d) { return meme_detail::beat(t,a,b,c,d); };
    constexpr double tiny = .00001;
    switch (f.kind) {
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
