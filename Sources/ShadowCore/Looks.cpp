// Profiles for the + creator. Colour and sculpt the rest mesh once, before skinning.
// The same surface can be brought back to Blender by Art/Pipeline/Looks.
// No new .cat files, animation tracks, per-frame work or master-list entries.
#include "Model.hpp"
#include <cstring>

namespace {
using shadow::V3;
using Ink = V3;
constexpr Ink ink(uint32_t hex) {
    return {double((hex >> 16) & 255), double((hex >> 8) & 255), double(hex & 255)};
}
constexpr Ink milk = ink(0xfffaf3), cream = ink(0xffe9c6), coal = ink(0x272333);
enum Look {
    Snowshoe = 1,
    Tortie,
    Silver,
    Van,
    Oriental,
    Somali,
    Harlequin,
    Calico,
    Shiba,
    Collie,
    Beagle,
    Merle,
    Rottweiler,
    Labrador,
    Samoyed,
    Heeler,
    // Saved pets identify coats by key. Keep the original atlas rows and
    // indices intact for clients that cache them.
    Shell, Smoke, Mau, Flame, Blue, TortiePoint, Abyssinian, Magpie,
    Bernese, Cavalier, Kelpie, Dapple, Toller, Sheltie, Boston, Setter,
    LastLook = Setter
};
// Keep the keys stable. A user's preferred eye or coat colour overrides only that dye.
constexpr SCLookInfo book[] = {
    {},
    {"snowshoe", "Snowshoe", "Latte", 0xf1d5ba, 0x72d7ff, 0x72d7ff, 0x91d7f9, 0x815d60, 0},
    {"tortie", "Tortoiseshell", "Domino", 0x302634, 0xffbe40, 0xa2db71, 0xffb770, 0x96625d, 0},
    {"silver", "Silver tabby", "Pebble", 0xe6e1df, 0x83dcac, 0x83dcac, 0xa8dfce, 0x676682, 0},
    {"van", "Turkish Van", "Mochi", 0xfffbf7, 0x5dbbfb, 0xffae32, 0xffb996, 0xbb8070, 0},
    {"oriental", "Oriental", "Latte", 0x69413c, 0xabe765, 0xabe765, 0xcce18d, 0x643e40, 0},
    {"somali", "Somali", "Atlas", 0xe2813e, 0x94d980, 0x94d980, 0xffcf76, 0x965343, 0},
    {"harlequin", "Harlequin", "Miso", 0xfffcf5, 0xffb744, 0xffb744, 0xb9b6f7, 0x766985, 0},
    {"dilute", "Dilute calico", "Dumpling", 0xfff2df, 0x639bab, 0x639bab, 0xffb6bd, 0xb3888f, 0},
    {"shiba", "Shiba Inu", "Koda", 0xed8c3d, 0xaf6130, 0xaf6130, 0xffbe7b, 0xa05a34, 1},
    {"collie", "Border collie", "Koda", 0x2d2b40, 0xab6032, 0xab6032, 0xaedc9e, 0x6e6276, 1},
    {"beagle", "Beagle", "Pepper", 0xd7813a, 0x975031, 0x975031, 0xffca68, 0x955141, 1},
    {"merle", "Blue merle", "Sunny", 0x9ca9c5, 0x79ccff, 0x975539, 0x98cfea, 0x646782, 1},
    {"rottie", "Rottweiler", "Bruno", 0x302a35, 0xb27142, 0xb27142, 0xf5ac7f, 0x705157, 1},
    {"lab", "Chocolate Lab", "Sunny", 0x794836, 0xdbaa63, 0xdbaa63, 0xf2c284, 0x68403a, 1},
    {"samoyed", "Samoyed", "Koda", 0xfffdf6, 0x735053, 0x735053, 0xb0ccfe, 0x9494b4, 1},
    {"heeler", "Red heeler", "Biscuit", 0xc96535, 0x914730, 0x914730, 0xfda582, 0x925243, 1},
    {"shell", "Golden shell", "Mochi", 0xf8ad4d, 0x74cd8f, 0x74cd8f, 0xffd574, 0xa96b44, 0},
    {"smoke", "Black smoke", "Atlas", 0x363345, 0xffb543, 0xffb543, 0xc9b5ff, 0x766882, 0},
    {"mau", "Egyptian Mau", "Chai", 0xc9c4be, 0x9fda69, 0x9fda69, 0xc1d99a, 0x686279, 0},
    {"flame", "Flame point", "Latte", 0xffedcf, 0x65caff, 0x65caff, 0xffb68c, 0xb17661, 0},
    {"rblue", "Russian blue", "Latte", 0x7083a4, 0x9ee273, 0x9ee273, 0xb6d8ef, 0x53516e, 0},
    {"pointpatch", "Tortie point", "Miso", 0xeee1cd, 0x75ccfc, 0x75ccfc, 0xf6bea5, 0x967282, 0},
    {"aby", "Abyssinian", "Chai", 0xc2602e, 0xc2e174, 0xc2e174, 0xffbf83, 0x854032, 0},
    {"magpie", "Magpie", "Dumpling", 0x282739, 0xffb539, 0x7ed2c5, 0x99d7d5, 0x786680, 0},
    {"berner", "Bernese", "Sunny", 0x302e39, 0xd79454, 0xd79454, 0xeab396, 0x766272, 1},
    {"cavalier", "Cavalier", "Pepper", 0xb6542c, 0x9c5d39, 0x9c5d39, 0xffbc88, 0x914f43, 1},
    {"kelpie", "Kelpie", "Koda", 0x6f382a, 0xe2ad59, 0xe2ad59, 0xf6b784, 0x683830, 1},
    {"dapple", "Silver dapple", "Frankie", 0xa29ca8, 0x91d6ff, 0xd68b4f, 0xb4cefb, 0x605674, 1},
    {"toller", "Toller", "Sunny", 0xda632c, 0xc17740, 0xc17740, 0xffac77, 0x933e37, 1},
    {"sheltie", "Sheltie", "Koda", 0xcf7936, 0xac683c, 0xac683c, 0xf4bd72, 0x894d41, 1},
    {"boston", "Boston terrier", "Biscuit", 0x342d36, 0xb36739, 0xb36739, 0xbfadfd, 0x675569, 1},
    {"setter", "English setter", "Pepper", 0xfff9ef, 0xa66344, 0xa66344, 0xffce88, 0xaf7958, 1}};
static_assert(sizeof(book) / sizeof(*book) == LastLook + 1);
inline double ramp(double a, double b, double value) {
    const double t = std::clamp((value - a) / (b - a), 0., 1.);
    return t * t * (3 - 2 * t);
}
inline double soft(double d, double feather = .032) {
    return ramp(-feather, feather, d);
}
inline Ink blend(Ink a, Ink b, double t) {
    return a + (b - a) * t;
}
inline double sq(double x) {
    return x * x;
}
inline double oval(double x, double y, double w, double h, double feather = .22) {
    return soft(1 - sq(x / w) - sq(y / h), feather);
}
// A continuous marbling field, evaluated in rest space. Stripe frequencies stay
// well below the sampling rate of the cheek and flank meshes.
inline double marble(double x, double y, double z, double scale) {
    const double a = x * scale, b = y * scale, c = z * scale;
    return .43 * std::sin(1.7 * a + b - .64 * c + std::sin(c + .53 * b)) +
           .31 * std::sin(1.31 * c - 1.56 * b + .24 * a + std::cos(2.19 * a - .9 * b)) +
           .18 * std::cos(3.9 * b + 2.54 * c - 1.7 * a) + .08 * std::sin(5.24 * a - 3.1 * c + 1.7 * b);
}
struct Spot {
    double x, y, z, ax, h, front, t;
    // The chest curves down between the legs. Don't bridge across the hind legs.
    double bib(double width, double depth, double fuzz = .045) const {
        return soft(-y - depth - .48 * sq(x / width) + .23 * (z - .89), fuzz) * ramp(.18, .58, z);
    }
    double toe(double height, double variation = .035) const {
        return soft(height - z + variation * (x + .5 * std::sin(11 * y + 3 * x)), .034);
    }
    double nose(double width, double height, double fuzz = .036) const {
        return soft(height - h - .21 * sq(x / width), fuzz) * ramp(.08, .32, front);
    }
    double blaze(double half, double spread, double top = .65) const {
        const double line = .013 * std::sin(10 * h) + .035 * h;
        const double edge = half + spread * sq(std::max(.0, .122 - h)) - std::abs(x - line);
        return soft(edge, .02) * ramp(.05, .36, front) * soft(top - h, .066);
    }
    double brow(double width = .101) const {
        return oval(ax - .306, h - .181 + .22 * (ax - .306), width, .056, .30) * ramp(.33, .45, front);
    }
    double noise(double rate) const { return marble(x, y, z, rate); }
    double band(double repeats, double bend = .12) const {
        return .5 + .5 * std::cos(6.2831853 * repeats * t + bend * std::sin(x * 12 + z * 4));
    }
    double temple() const {
        // Two fine cheek streaks fan away from the outer eye. Neither
        // continues across the mouth when the animal turns.
        const double line = h + .122 - .58 * (ax - .38);
        const double marks = std::max(soft(.020 - std::abs(line), .012),
                                      soft(.023 - std::abs(line + .111 + .23 * (ax - .40)), .013));
        return marks * ramp(.349, .47, ax) * ramp(-.048, .27, front);
    }
    double crown() const {
        const double fork = std::abs(ax - .121 - .22 * h + .021 * std::cos(16 * h));
        return std::max(soft(.034 - fork, .024), soft(.028 + .018 * h - ax, .013))
             * ramp(.109, .235, h) * ramp(.64, .354, h) * ramp(-.12, .16, front);
    }
    double spots(double freq) const {
        // Broken rows of spots in the same coordinates on both sides of a
        // UV seam. Their placement remains fixed during a roll.
        const double u = freq * (y - .174 * z + .037 * std::sin(7*z+2*x));
        const double v = freq * (z + .124 * std::sin(4 * y) + .047 * std::cos(x*7+y*3));
        const double i = std::floor(u), j = std::floor(v);
        const double seed = i * 31.67 + j * 13.34 + .72 * x;
        const double du = u - i - .50 - .19 * std::sin(seed);
        const double dv = v - j - .50 - .19 * std::cos(seed * 2.71);
        const double fleck = soft(.052 + .026 * std::sin(1.31 * seed)
                                  - sq(.91 * du + .18 * dv) - sq(1.23 * dv), .032);
        return fleck * ramp(.138, .306, ax);
    }
};
Ink catFur(int style, int part, const Spot &p, Ink base) {
    const auto [x, y, z, a, h, f, t] = p;
    const bool tail = part == 1, head = part == 2;
    switch (style) {
    case Shell: {
        const Ink honey = ink(0x98532f), bib = ink(0xffefd1);
        if (tail)
            return blend(blend(base, honey, p.band(4.1) * .19), honey, ramp(.81,.968,t));
        if (head) {
            Ink cap = blend(base, honey, .54 * ramp(.184, .688, h));
            cap = blend(cap, honey, .71 * std::max(p.crown(), p.temple()));
            double cheeks = soft(-h - .078 + .28 * a, .081) * ramp(.02,.36, f);
            return blend(cap, bib, std::max({p.brow(), cheeks, p.nose(.66, -.032, .104)}));
        }
        auto fur = blend(base, honey, .38 * ramp(.81,1.49,z));
        return blend(fur, bib, std::max({p.bib(.87, .55, .13), p.toe(.214), ramp(.702,.341,z) * .91}));
    }
    case Smoke: {
        const auto mist = ink(0xd8d9ed);
        const double tufts = .078 * p.noise(6.1);
        if (tail) return blend(base,mist,(.35 + tufts + .16 * p.band(4.1)) * ramp(.965,.39,t));
        if (head) {
            const double beard = soft(-h - .22 + .277 * a + tufts, .116);
            return blend(base,mist,.72 * beard + .18 * p.brow(.124));
        }
        const double mane = p.bib(.795, .201 + tufts, .135) * ramp(.324, .707, z);
        return blend(base,mist,std::max(.76 * mane,.32 * ramp(1.39,.666,z)*ramp(.19,.64,z)));
    }
    case Mau: {
        const auto slate = ink(0x514c50);
        if (tail) return blend(base,slate,std::max(ramp(.45,.82,p.band(5.94)),ramp(.846,.93,t)));
        if (head) {
            auto fur = blend(base, milk, p.nose(.61,-.124,.054));
            double line = soft(.034 - std::abs(a - .078 - h*.84), .019) *
                          ramp(.14,.25,h) * ramp(.51,.25,h) * ramp(.05,.28,f);
            return blend(fur,slate,std::max({p.crown(),p.temple(), .69 * line, .49 * ramp(.35,.64,h)}));
        }
        auto fur = blend(base,milk,std::max(.77*p.bib(.79,.63),ramp(.52,.13,z)));
        const double trail = ramp(.98,1.18,z) * soft(.049 - a + .02 * std::sin(y*22), .034);
        return blend(fur,slate,.92 * std::max(trail, p.spots(4.32) * ramp(.267,.51,z)));
    }
    case Flame:
    case TortiePoint: {
        const bool flame = style == Flame;
        const double patch = ramp(-.24,.07, .84*p.noise(3.58) + .41*x + .11*p.noise(11.));
        Ink dye = flame ? ink(0xfa9657) : blend(ink(0x625064), ink(0xdf9360), patch);
        if (tail) return blend(base,dye,ramp(-.14,.548,t) * (.78+.22*p.band(5.42)));
        if (head) {
            const double mask = ramp(.578,.318,std::sqrt(sq(x) + sq((h + .05)*1.25))) * ramp(.05,.28,f);
            const double ear = ramp(.23,.552,h) * ramp(.10,.28,a);
            auto fur = blend(base,dye,std::max(mask*(flame ? .74 : .936),ear));
            if (flame) fur = blend(fur,ink(0xd76d38),.66*std::max(p.crown(),p.temple()));
            const double blaze = flame ? .45*p.blaze(.012,.8,.175) : p.blaze(.019,.68,.274);
            return blend(fur, milk, std::max(blaze,p.nose(.53,-.14,.084)));
        }
        return blend(base,dye,std::max(ramp(.62,.091,z),.17*ramp(.75,1.48,z)));
    }
    case Blue: {
        const Ink frost = ink(0xcbd6e0), ocean = ink(0x424965);
        if (tail) return blend(base, ocean, .39 * ramp(.29,.89,t));
        if (head) {
            const Ink cap = blend(base, ocean, .51*ramp(.21,.73,h));
            const double smile = oval(a-.201,h+.211-.32*(a-.21),.233,.089,.62) * ramp(.18,.459,f);
            return blend(cap,frost,.59 * std::max(smile,p.nose(.54,-.133,.142)));
        }
        return blend(blend(base,ocean,.36*ramp(.91,1.55,z)),frost,
                     .41 * std::max(p.bib(.66,.557,.118),ramp(.62,.181,z)));
    }
    case Abyssinian: {
        const Ink mantle = ink(0x5f322c), throat = ink(0xffce91);
        if (tail) return blend(base,mantle,.38+.62*ramp(.70,.893,t));
        if (head) {
            const double cap = std::max({p.crown()*.69,p.temple(),ramp(.353,.671,h)*.91});
            return blend(blend(base,mantle,cap),throat,std::max(p.nose(.6,-.104,.072),.91*p.brow(.123)));
        }
        const double back = soft(.13-a+.026*std::sin(y*13),.134) * ramp(.992,1.227,z);
        return blend(blend(base,mantle,.78*back+.085*(1+p.noise(15.7))),throat,
                     .77 * std::max(p.bib(.741,.536,.107),ramp(.818,.426,z)*ramp(.197,.432,z)));
    }
    case Magpie: {
        if (tail) return blend(base, milk, ramp(.77,.829,t));
        if (head) {
            const double cap = soft(h-.276+.35*x+.008*std::sin(x*18),.027);
            const double patch = oval(x-.353,h-.067,.284,.382,.19)*ramp(-.064,.183,f);
            const double dot = oval(x+.416, h+.144, .052, .046,.33)*ramp(.17,.39,f);
            return blend(milk,base,std::max({cap,patch,dot}));
        }
        const double saddle = soft(z-.72+.286*x+.103*std::sin(6*y-1.1),.054);
        const double spot = oval(y-.48,z-.647,.249,.132,.312);
        return blend(milk,base,std::max(saddle,spot)*(1-p.bib(.74,.495)));
    }
    case Snowshoe: {
        const auto seal = ink(0x59404a), tan = ink(0xb28a75);
        if (tail)
            return blend(tan, seal, ramp(.03, .53, t));
        if (head) {
            const double mask =
                ramp(.73, .46, std::sqrt(sq(x) + sq(1.17 * (h + .11)))) * ramp(.03, .4, f);
            const double ears = ramp(.28, .50, h) * ramp(.16, .32, a);
            Ink face = blend(base, seal, std::max(mask, ears));
            return blend(face, milk, std::max(p.nose(.54, -.165), p.blaze(.008, 2.6, .092)));
        }
        Ink coat = blend(base, tan, ramp(.83, 1.39, z) * .60);
        coat = blend(coat, seal, ramp(.75, .36, z));
        return blend(coat, milk, std::max(p.toe(y < 0 ? .228 : .278), p.bib(.58, .646, .13)));
    }
    case Tortie: {
        const auto copper = ink(0xe47a35), honey = ink(0xffc16c);
        const double curl = p.noise(4.32), rip = p.noise(11.6);
        double spot = .75 * curl + .25 * rip - .124;
        if (head) {
            const double split = std::tanh(6.8 * (x + .05 * std::sin(9 * h) + .10 * h));
            spot = spot * (1 - .61 * ramp(.08, .44, f)) + ramp(.19, .5, f) * (.51 * split - .13);
        }
        Ink fur = blend(base, copper, soft(spot, .119));
        fur = blend(fur, honey, .86 * ramp(.16, .51, spot - .17 * rip));
        if (head) {
            const double fleck = oval(x + .37, h + .248, .083, .058) * ramp(.22, .44, f);
            fur = blend(fur, honey,
                        std::max(fleck, oval(x + .145, h - .195, .064, .098) * ramp(.34, .48, f)));
        }
        if (part == 0)
            fur = blend(fur, cream, .94 * std::max(p.bib(.34, .875), x < 0 && y < 0 ? p.toe(.152) : 0.));
        return fur;
    }
    case Silver: {
        const auto slate = ink(0x414258);
        if (tail)
            return blend(base, slate, std::max(ramp(.875, .919, t), ramp(.38, .67, p.band(5.2, .5))));
        if (head) {
            const double rake = a + .18 * h - .105 * std::sin(4.8 * h);
            const double stripe = soft(.040 - std::abs(rake - .050), .018) * ramp(.08, .25, h) +
                                  soft(.047 - std::abs(rake - .212), .017) * ramp(.125, .34, h);
            const double cheek = std::max(oval(a - .577, h + .095 - .39 * (a - .49), .207, .033),
                                          oval(a - .585, h + .202 - .44 * (a - .49), .165, .038));
            Ink fur =
                blend(base, slate, std::clamp(std::max(stripe, cheek) * ramp(-.21, .23, f), 0., 1.));
            return blend(fur, milk, p.nose(.54, -.136, .084));
        }
        const double bend = y + .186 * std::sin(3.14 * z) + .16 * std::cos(6.1 * x + 2.8 * y);
        const double lines = ramp(.53, .82, std::cos(bend * 18)) * ramp(.46, 1., z);
        Ink fur = blend(base, slate, std::max(lines, .63 * ramp(1.08, 1.36, z)));
        return blend(fur, milk, std::max(p.toe(.196), p.bib(.81, .538, .12)));
    }
    case Van: {
        const auto ginger = ink(0xed8133), stripe = ink(0xc35222);
        if (tail)
            return blend(ginger, stripe, .8 * ramp(.42, .86, p.band(5, .9)));
        if (head) {
            const double caps = soft(h - .097 + .20 * a - .04 * std::sin(10 * x), .032) *
                                soft(a - .042 - .044 * std::max(.0, f) + .06 * std::sin(6 * h), .021);
            const double dash = oval(a - .186 + h * .13, h - .27, .043, .19) * ramp(.22, .39, f);
            return blend(base, blend(ginger, stripe, dash), caps);
        }
        return blend(base, ginger, oval(x + .21, y - .70, .328, .276) * ramp(.61, 1.14, z));
    }
    case Oriental: {
        const auto dark = ink(0x351f30), silk = ink(0xc88765);
        if (tail)
            return blend(base, dark, ramp(.03, .76, t));
        if (head) {
            Ink fur = blend(base, dark, .6 * ramp(.10, .62, h));
            return blend(fur, silk, .54 * p.nose(.29, -.139, .13));
        }
        return blend(blend(base, dark, .65 * ramp(.75, .16, z)), silk, .37 * p.bib(.58, .63, .16));
    }
    case Somali: {
        const auto sable = ink(0x6a342a), oat = ink(0xffdb9f);
        if (tail)
            return blend(base, sable, std::max(.32, ramp(.52, .91, t)));
        if (head) {
            const double point = soft(h - .30 - .19 * a, .148);
            const double line =
                oval(a - .457, h - .022 - .643 * (a - .46), .212, .041) * ramp(.10, .36, f);
            Ink fur = blend(base, sable, std::max(line, .58 * point));
            return blend(fur, oat, std::max(p.nose(.522, -.121, .063), .72 * p.brow(.116)));
        }
        const double dorsal = .87 * ramp(.96, 1.39, z) * ramp(.44, .08, a);
        return blend(blend(base, sable, dorsal), oat, std::max(p.bib(.93, .54, .117), .5 * p.toe(.24)));
    }
    case Harlequin: {
        if (tail)
            return blend(coal, base, ramp(.811, .855, t));
        if (head) {
            const double island =
                oval(x + .352 - .24 * h, h - .03, .291, .348, .122) * ramp(.05, .347, f);
            const double fringe = soft(h - .312 + x * .25, .045) * ramp(-.18, .223, x);
            const double beauty = oval(x - .378, h + .256, .039, .041) * ramp(.19, .297, f);
            return blend(base, coal, std::max({fringe, island, beauty}));
        }
        const double cape = oval(y - .518, z - 1.18, .477, .501, .096);
        const double flank = oval(y + .248, z - .937, .165, .191, .147) * ramp(.29, .47, x);
        const double heel = oval(y + .43, z - .142, .234, .158) * ramp(.07, .23, -x);
        return blend(base, coal, std::max({cape, flank, heel}));
    }
    case Calico: {
        const auto lilac = ink(0x8888a0), rose = ink(0xf1ab79);
        if (tail)
            return blend(blend(lilac, rose, ramp(.446, .492, t)), base, ramp(.823, .872, t));
        if (head) {
            const auto edge = h - .146 + .53 * a + .039 * std::sin(10 * x + 4 * h);
            const auto cap =
                soft(edge, .033) * soft(std::abs(x + .096 * std::sin(5 * h)) - .090 + .28 * h, .035);
            return blend(base, blend(rose, lilac, ramp(-.034, .024, x - .176 * h)), cap);
        }
        Ink fur = blend(base, lilac, oval(y - .68, z - .8, .45, .523, .15));
        return blend(fur, rose, oval(y + .188, z - 1.27, .36, .529, .14) * ramp(-.35, .1, x));
    }
    default:
        return base;
    }
}

Ink dogFur(int style, int part, const Spot &p, Ink base) {
    const auto [x, y, z, a, h, f, t] = p;
    const bool head = part == 2, tail = part == 1, flap = part >= 4;
    const auto rust = ink(0xd07136);
    switch (style) {
    case Bernese: {
        const auto copper = ink(0xc8662c);
        if (tail) return blend(base, milk, ramp(.762, .841, t));
        if (flap) return base;
        if (head) {
            const double cheeks = oval(a-.373,h+.181-.11*x,.212,.137,.24)*ramp(.105,.326,f);
            Ink fur = blend(base,copper,std::max(p.brow(.101),cheeks));
            return blend(fur,milk,std::max(p.nose(.646,-.087),p.blaze(.065,1.43,.566)));
        }
        const double stockings = soft(.657-z-.12*y,.064);
        return blend(blend(base,copper,stockings),milk,std::max(p.toe(.239),p.bib(.94,.522,.083)));
    }
    case Cavalier: {
        const Ink umber = ink(0x803028);
        if (tail) return blend(base,milk,ramp(.28,.49,t+.023*std::cos(14*x)));
        if (flap) return blend(base,umber,.12+.49*ramp(1.89,1.17,z)+.089*std::cos(21*y+4*z));
        if (head) {
            const double blaze = p.blaze(.163,.851,.72);
            const double dot = oval(x+.017,h-.387,.076,.083,.32)*ramp(.088,.306,f);
            return blend(base,milk,std::max(blaze,p.nose(.81,-.088,.038))*(1-dot));
        }
        double spots = std::max(oval(y-.582,z-1.064,.52,.408,.211),
                                oval(y+.39-.176*x,z-1.18,.24,.33,.294));
        return blend(milk,base,spots);
    }
    case Kelpie: {
        const auto toast = ink(0xe69c56), bean = ink(0x4c2929);
        if (tail) return blend(base,bean,ramp(.083,.788,t));
        if (head) {
            auto mask = blend(base,bean,.71*ramp(.277,.67,h));
            auto stripe = oval(a-.434,h+.211-.28*(a-.51),.194,.097)*ramp(.08,.381,f);
            return blend(mask,toast,std::max({p.brow(.084),stripe,.88*p.nose(.418,-.104)}));
        }
        const double bib = std::max(.83*p.bib(.49,.737+.071*std::cos(8*z+.67*x),.125), .35*ramp(.747,.41,z));
        return blend(blend(base,bean,.6*ramp(.879,1.54,z)),toast,std::max(bib,p.toe(.385,.061)));
    }
    case Dapple: {
        const Ink peat = ink(0x38313e), gold = ink(0xd58444);
        const double patches = p.noise(6.24)+.21*p.noise(14.2);
        Ink spots = blend(base,peat,ramp(.013,-.262,patches));
        if (tail) return blend(spots,peat,ramp(.643,.94,t));
        if (flap) return blend(spots,peat,.66*ramp(1.988,1.39,z));
        if (head) {
            const double patch = oval(x-.267,h-.082,.31,.36,.25)*ramp(.04,.23,f);
            Ink cap = blend(spots,peat,patch);
            const auto side = oval(a-.467,h+.174,.166,.116)*ramp(.027,.268,f);
            return blend(cap,gold,std::max({p.brow(.09),side,p.nose(.592,-.103,.058)}));
        }
        return blend(spots,gold,std::max(p.toe(.336),p.bib(.478,.66+.053*std::sin(11*z),.12)));
    }
    case Toller: {
        const Ink russet=ink(0x983534);
        if (tail) return blend(base, milk, ramp(.614,.729,t+.034*std::sin(15*y)));
        if (flap) return blend(base,russet,.39 + .31*ramp(1.88,1.33,z));
        if (head) {
            auto fur = blend(base,russet,.53*ramp(.2,.608,h));
            return blend(fur,milk,std::max(p.nose(.58,-.126,.059), p.blaze(.037,1.28,.323)));
        }
        Ink fur = blend(base, ink(0xffb655), .51*ramp(1.28,.52,z));
        return blend(fur,milk,std::max(p.toe(.266,.095),p.bib(.952,.506+.023*std::cos(26*x))));
    }
    case Sheltie: {
        const Ink dark = ink(0x523337), tea = ink(0xe99d50);
        if (tail) {
            auto tip = blend(base,dark,ramp(.064,.551,t));
            return blend(tip,milk,ramp(.624,.718,t+.02*std::sin(17*x)));
        }
        if (head) {
            auto ears = ramp(.211,.624,h) + .46*ramp(.42,.648,a)*ramp(-.191,.26,h);
            auto fur = blend(base,dark,std::clamp(ears-p.brow(.148),0.,1.));
            fur = blend(fur,tea,p.brow(.14));
            const double fringe = soft(-.261-h+.139*a+.024*std::cos(a*42),.051);
            return blend(fur,milk,std::max({fringe,p.nose(.68,-.074),p.blaze(.044,1.33,.447)}));
        }
        const double ruff = soft(-.218-y+.091*x+.04*std::sin(19*x),.068);
        const auto sable = blend(base,dark,.86*ramp(.798,1.437,z+.046*p.noise(7.1)));
        return blend(sable,milk,std::max({ruff*ramp(.27,.692,z),p.bib(.99,.491),p.toe(.35,.077)}));
    }
    case Boston: {
        if (tail) return base;
        if (head) {
            const auto bib = p.nose(.668,-.038);
            const double bridge = p.blaze(.084,.98,.559);
            const auto spot = oval(x+.213,h+.156,.049,.043,.38)*ramp(.157,.384,f);
            return blend(base,milk,std::max(bib,bridge)*(1-spot));
        }
        const auto brindle=blend(base,rust,.283*ramp(.166,.55,p.noise(9.3)));
        const double scarf = soft(-.208-y-.146*z+.029*std::sin(x*14),.03);
        return blend(brindle,milk,std::max({p.bib(1.11,.346),p.toe(.303),scarf*ramp(.319,.83,z)}));
    }
    case Setter: {
        const auto ginger=ink(0xd88839);
        if (tail) return blend(base,ginger,.668*ramp(.36,.027,t));
        if (flap) return blend(base,ginger,std::clamp(.75+.44*p.noise(8.6),0.,1.));
        if (head) {
            auto patch=oval(x+.367,h-.089,.319,.379,.25)*ramp(-.16,.33,f);
            auto ear=soft(a-.349+.439*h,.06)*ramp(-.16,.183,h);
            const auto freckles = std::max({oval(x-.119,h+.106,.031,.028),
                oval(x-.211,h+.163,.042,.037), oval(x+.062,h+.176,.035,.03)})*ramp(.23,.37,f);
            return blend(base,ginger,std::max({patch,ear,freckles}));
        }
        const double flank=oval(y-.551+.266*x,z-1.097,.314,.352,.16);
        return blend(base,ginger,std::max(flank, p.spots(6.87)*ramp(-.51,.053,p.noise(3.04))));
    }
    case Shiba: {
        const auto oat = ink(0xffedcf);
        if (tail)
            return blend(base, oat, ramp(.65, .96, t));
        if (head) {
            const double bib = p.nose(.74, -.111, .048);
            const double smile =
                oval(a - .458, h + .179 - .31 * (a - .45), .212, .15, .34) * ramp(.07, .409, f);
            const double mask = soft(-.22 - h + .25 * a, .046) * ramp(.0, .3, f);
            Ink fur = blend(base, ink(0xb35432), .72 * ramp(.31, .86, h));
            return blend(fur, oat, std::max({bib, smile, mask, p.brow(.089)}));
        }
        return blend(base, oat,
                     std::max({p.toe(.244), p.bib(.99, .427, .125), .86 * ramp(.706, .339, z)}));
    }
    case Collie: {
        if (tail)
            return blend(base, milk, ramp(.67, .751, t - .075 * std::sin(z * 10 + 4 * x)));
        if (head) {
            const double tuck =
                soft(.124 - a - .108 * h + .034 * std::sin(8 * h + 3 * x) + .046 * x, .020) *
                ramp(.01, .243, f);
            const double muzzle = p.nose(.727, -.046, .043);
            return blend(base, milk, std::max(tuck, muzzle));
        }
        const double collar = soft(.226 - std::abs(y + .518 - .187 * z + .063 * std::sin(12 * x)), .055);
        return blend(base, milk, std::max({p.toe(.32), p.bib(.766, .495), collar * ramp(.55, .86, z)}));
    }
    case Beagle: {
        if (tail)
            return blend(blend(coal, base, ramp(.341, .463, t)), milk, ramp(.66, .74, t));
        if (flap)
            return blend(base, ink(0x693831), .27 + .68 * ramp(1.897, 1.122, z));
        if (head) {
            const double trail = p.blaze(.056, 1.34, .593);
            Ink fur = blend(base, ink(0x803932), .65 * ramp(.275, .594, h));
            return blend(fur, milk, std::max(trail, p.nose(.72, -.082)));
        }
        const double arch = ramp(-.403, -.152, y) * ramp(.976, .827, y);
        const double saddle = soft(z - .71 - .37 * sq(y - .198) + .066 * std::sin(6 * y - 3 * x), .058);
        Ink fur = blend(base, coal, saddle * arch);
        return blend(fur, milk, std::max({p.bib(1.09, .406), p.toe(.378), .72 * ramp(.769, .384, z)}));
    }
    case Merle: {
        const double mottled = p.noise(head ? 4.75 : 6.92) + .22 * p.noise(15.6);
        Ink coat = blend(base, ink(0xdee2f1), .82 * ramp(.03, .49, mottled));
        coat = blend(coat, ink(0x393748), ramp(-.076, -.32, mottled));
        if (tail)
            return blend(coat, milk, ramp(.759, .826, t));
        if (flap)
            return blend(coat, coal, ramp(1.77, 1.36, z));
        if (head) {
            const double dark = oval(x - .304, h + .005, .223, .222, .45) * ramp(.28, .418, f);
            coat = blend(coat, coal, dark * .98);
            const double points =
                std::max(p.brow(.123), oval(a - .486, h + .197, .16, .117) * ramp(.17, .35, f));
            coat = blend(coat, ink(0xe39a52), points);
            return blend(coat, milk, std::max(p.blaze(.073, 1.1, .532), p.nose(.62, -.092)));
        }
        coat = blend(coat, rust, ramp(.789, .411, z));
        return blend(coat, milk,
                     std::max({p.toe(.241), p.bib(.923, .475, .069),
                               soft(-.218 - y + .073 * std::cos(13 * x), .048) * ramp(.63, .88, z)}));
    }
    case Rottweiler: {
        if (tail || flap)
            return base;
        const auto tan = ink(0xc56e39);
        if (head) {
            const double cheek = oval(a - .408, h + .224, .198, .105, .26) * ramp(.15, .364, f);
            const double muzzle = p.nose(.452, -.126) * ramp(-.389, -.244, h);
            return blend(base, tan, std::max({p.brow(.104), cheek, muzzle}));
        }
        const double bib =
            oval(a - .207, z - .834 + .31 * (a - .18), .161, .082, .29) * ramp(-.6, -.794, y);
        return blend(base, tan, std::max(p.toe(.428, .107), bib));
    }
    case Labrador: {
        const auto coffee = ink(0x472837);
        if (flap)
            return blend(base, coffee, .34 + .43 * ramp(2., 1.29, z));
        if (head) {
            Ink fur = blend(base, ink(0xba7850), .82 * p.nose(.459, -.138, .142));
            return blend(fur, coffee, .41 * ramp(.22, .597, h));
        }
        return tail ? blend(base, coffee, .38 * t)
                    : blend(base, ink(0xd79567), .54 * p.bib(.637, .706, .169));
    }
    case Samoyed: {
        const auto ice = ink(0xdecfcd);
        if (tail)
            return blend(ice, base, ramp(.01, .62, t));
        if (head) {
            Ink fur = blend(base, ice, ramp(.23, .71, h) * .49);
            const double smile =
                oval(a - .259, h + .232 - .36 * (a - .25), .155, .043) * ramp(.355, .527, f);
            return blend(fur, ink(0xbe9f93), .36 * smile);
        }
        return blend(base, ice, .52 * ramp(.728, .423, z) * ramp(.055, .372, z));
    }
    case Heeler: {
        const auto cinnamon = ink(0x98452d);
        // Small islands in a roan coat. Break up the diagonal bands of a
        // wave field with individually placed, rounded dots in two scales.
        const auto flecks = [](double u, double v, double w) {
            const int i = int(std::floor(u)), j = int(std::floor(v)), k = int(std::floor(w));
            const double a = std::sin(i * 312.57 + j * 97.04 + k * 112.71);
            const double b = std::sin(i * 27.63 + j * 16.1 + k * 7.8);
            const double d =
                sq(u - i - .5 - .19 * a) + sq(v - j - .5 + .18 * b) + sq(w - k - .5 - .17 * a * b);
            return ramp(.173 + .04 * b, .021, d);
        };
        const double freckle = std::max(flecks(x * 5.32 + y, y * 5.18 - z, z * 6.22 - x),
                                        .77 * flecks(y * 8.13 - z, z * 7.14 + x, x * 7.72 + y));
        Ink tick = blend(cream, base, .29 + .14 * p.noise(4.65) + .53 * freckle);
        if (tail)
            return blend(tick, base, ramp(.243, .54, t));
        if (head) {
            Ink fur = blend(cream, base, .21 + .55 * freckle);
            const double mask = oval(x + .385 - .15 * h, h - .107, .287, .499, .17) * ramp(.01, .28, f);
            fur = blend(fur, cinnamon, std::max(mask, soft(h - .309 + .162 * a, .057)));
            return blend(fur, milk, std::max(p.blaze(.034, .783, .493), p.nose(.518, -.152, .074)));
        }
        return blend(tick, cream, std::max(p.bib(.55, .754, .083), p.toe(.193)));
    }
    default:
        return base;
    }
}

// Widen just the jowls and crown. Keep the muzzle, eyes, pad contact points
// and hat seat. The ears bend around their actual attachment to the skull.
struct Cut {
    double cheek, earOut, earUp, bib, tail;
};
constexpr Cut shape[] = {{},
                         {.044, -.027, -.084, .019, .011},
                         {-.009, .018, .023, 0., .008},
                         {.034, .018, .048, .014, .014},
                         {.012, -.032, .078, .024, -.013},
                         {-.067, .118, .131, -.024, -.015},
                         {-.017, .042, -.025, .025, .036},
                         {.027, -.05, -.049, .019, .012},
                         {.022, .018, -.023, .017, .015},
                         {.041, -.036, -.127, .017, .032},
                         {-.036, .068, -.056, .029, .017},
                         {.016, .013, -.142, .006, -.003},
                         {.021, .024, .111, .032, .040},
                         {.059, -.026, .043, .05, .017},
                         {.04, -.011, -.037, .012, -.016},
                         {.079, -.04, -.17, .049, .063},
                         {-.034, -.037, .091, -.042, -.028},
                         {.071, -.021, -.051, .025, .035},
                         {.044, -.020, .078, .052, .059},
                         {-.026, .039, .065, -.008, -.011},
                         {.019, .024, -.012, .013, .014},
                         {-.041, .077, .105, .023, .006},
                         {.030, .043, .038, .044, .054},
                         {-.048, .089, .118, -.017, -.019},
                         {.055, -.036, -.055, .009, .025},
                         {.066, .037, -.085, .056, .047},
                         {.042, .058, -.172, .026, .049},
                         {-.040, .067, .094, -.012, -.029},
                         {.010, .048, -.056, .019, .011},
                         {-.019, .022, .078, .027, .038},
                         {.065, -.029, -.039, .061, .060},
                         {.046, -.046, .070, .017, -.012},
                         {-.039, .041, -.125, .031, .038}};
static_assert(sizeof(shape) / sizeof(*shape) == LastLook + 1);

void styleVertex(SCVertex &v, int part, int style, Ink coat, int joints) {
    auto *xyz = v.position;
    const double x = xyz[0], y = xyz[1], z = xyz[2], side = x < 0 ? -1 : 1;
    const bool dog = book[style].dog;
    double arc = 0, ear = 0;
    for (int i = 0; i < 4; ++i) {
        if (part == 1)
            arc += (int(v.bones[i]) - 31 + .46) * (v.weights[i] / 255.);
        else if (v.bones[i] == 7 || v.bones[i] == 12)
            ear += v.weights[i] / 255.;
    }
    const Spot p{x,
                 y,
                 z,
                 std::abs(x),
                 z - 1.484,
                 -y - .664,
                 std::clamp(arc / std::max(.7, joints - .99), 0., 1.)};
    const auto &cut = shape[style];
    double puff = 0;
    if (part == 0) {
        const double ruff = ramp(.58, .93, z) * ramp(1.64, 1.17, z);
        puff = cut.bib * ruff * (.52 + .48 * ramp(.1, -.45, y));
    } else if (part == 1) {
        puff = cut.tail * ramp(0, .286, p.t) * ramp(1.08, .86, p.t);
    } else if (part == 2) {
        // The ear and cheek are continuous with the skull. Keep all
        // displacement clear of the two eye sockets and the button nose.
        const double u = ear * ramp(.167, .746, p.h);
        const double jowl = ramp(.331, .613, p.ax) * ramp(.45, .061, p.h) * ramp(-.55, -.298, p.h);
        xyz[0] += float(side * (cut.earOut * u + cut.cheek * jowl));
        xyz[2] += float(cut.earUp * u);
        if (style == Collie || style == Sheltie) {
            const double fold = ear * ramp(.58, .852, p.h) *
                (style == Sheltie ? (x > 0 ? .91 : .72) : (x > 0 ? .08 : .94));
            xyz[1] -= float(.124 * fold);
            xyz[2] -= float(.057 * fold);
        }
        if (style == Samoyed || style == Collie || style == Sheltie || style == Bernese) {
            const double fluff = (.52 * std::cos((p.h + .202) * 34) + .74) * jowl * ramp(.46, .68, p.ax);
            xyz[0] += float(side * fluff * (style == Samoyed ? .050 : .032));
        }
    } else {
        // Separate drop ears. Swing the end away from the cheek as it
        // lengthens, leaving its root flush with the side of the skull.
        const double free = ramp(1.928, 1.307, z);
        xyz[0] += float(side * (cut.earOut + .45 * std::max(0., cut.cheek)) * free);
        xyz[2] += float(cut.earUp * free);
        if (style == Beagle)
            xyz[1] -= float(.048 * free);
        if (style == Cavalier || style == Setter) {
            // Pendulous ears flare toward the tip. The hinge stays put.
            const double fringe = .5 + .5 * std::cos(42 * y + 6 * z);
            xyz[1] += float((y + .694) * free * (style == Cavalier ? .26 : .18));
            xyz[2] -= float(.019 * free * fringe);
        }
    }
    if (puff != 0)
        for (int i = 0; i < 3; ++i)
            xyz[i] += float(puff * v.normal[i]);
    Ink dye = dog ? dogFur(style, part, p, coat) : catFur(style, part, p, coat);
    if (part == 2 && ear > .03 && p.h > .157) {
        const int pair = int(v.uv[0]);
        const double red = double(pair >> 8), green = double(pair & 255), blue = v.uv[1];
        const double lining = ramp(.048, .356, ear) * ramp(5., 35., red - green) *
                              ramp(-63., -4., blue - green) * ramp(-.06, -.73, v.normal[1]);
        // Tabby markings on the original parent have some ear weights.
        // Preserve the ear lining without carrying pink onto the forehead.
        const double inner = style <= Heeler ? lining :
            lining * ramp(.213,.368,p.ax) * ramp(.265,.477,p.h);
        dye = blend(dye, blend(ink(0xbd6678), ink(0xffbaa2), ramp(77, 216, red)), inner);
    }
    const auto channel = [](double n) { return int(std::clamp(n + .5, 0., 255.)); };
    v.uv[0] = float(256 * channel(dye.x) + channel(dye.y));
    v.uv[1] = float(channel(dye.z));
}
} // namespace

int32_t sc_look_count() {
    return LastLook;
}
SCLookInfo sc_look_info(int32_t index) {
    return index > 0 && index <= LastLook ? book[index] : SCLookInfo{};
}
int sc_model_look(const SCModel *model, int32_t index, int32_t tint, SCVertex *out, int32_t capacity) {
    if (!model || !out || index <= 0 || index > LastLook || capacity < model->mesh.vertexCount ||
        tint < -1 || tint > 0xffffff || model->dog != bool(book[index].dog) ||
        std::strcmp(model->name, book[index].base))
        return 0;
    const auto &m = model->mesh;
    const auto coat = ink(tint < 0 ? book[index].coat : uint32_t(tint));
    std::memcpy(out, m.vertices, size_t(m.vertexCount) * sizeof(SCVertex));
    std::vector<uint8_t> done(size_t(m.vertexCount));
    for (int n = 0; n < std::min(m.partCount, 6); ++n) {
        const auto &part = m.parts[n];
        if (n == 3 || m.paints[part.paint].kind != SCPaintDyed)
            continue;
        for (uint32_t i = 0; i < part.count; ++i) {
            const auto k = m.indices[part.first + i];
            if (!done[k]) {
                done[k] = 1;
                styleVertex(out[k], n, index, coat, model->tailLength);
            }
        }
    }
    return 1;
}
