#include "NewYear.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
using Ink = uint32_t;
constexpr double pi = 3.14159265358979323846;
constexpr double turn = pi * 2;
constexpr Ink pearl = 0xfff5cf, gold = 0xffba50, rose = 0xff7292, mint = 0x64f5ec;
constexpr Ink palette[] = {gold, rose, mint, 0xa996ff, 0xff9967};
double unit(double t) { return t - std::floor(t); }
double smooth(double t) {
    t = std::clamp(t, 0., 1.);
    return t * t * (3. - 2. * t);
}

// Seed each feature separately so a spent firework never changes the skyline.
struct Dice {
    uint32_t value;
    double next() {
        value = value * 1664525u + 1013904223u;
        return (value >> 8) * (1. / 16777216.);
    }
};

struct Print {
    SCNewYearMark *dest;
    int32_t capacity;
    double time;
    int32_t count = 0;

    void put(int kind, Ink rgb, double a, double x, double y, double u, double v = 0,
             double width = 0, double height = 0, Ink end = 0) {
        if (count >= capacity || a <= 0.001) return;
        dest[count++] = {kind, rgb, float(std::min(a, 1.)), float(x), float(y), float(u), float(v),
                         float(width), float(height), end};
    }
    void wash(double y, double h, Ink top, Ink bottom) {
        put(SCNewYearWash, top, 1, 0, y, 612, h, 0, 0, bottom);
    }
    void line(double x, double y, double u, double v, double w, Ink c, double a = 1) {
        put(SCNewYearLine, c, a, x, y, u, v, w);
    }
    void rect(double x, double y, double w, double h, Ink c, double a = 1) {
        put(SCNewYearRect, c, a, x, y, w, h);
    }
    void dot(double x, double y, double r, Ink c, double a = 1) {
        put(SCNewYearDisc, c, a, x, y, r, r);
    }
    void star(double x, double y, double r, Ink c, double a = 1) {
        put(SCNewYearSpark, c, a, x, y, r);
    }
    void glow(double x, double y, double rx, double ry, Ink c, double a) {
        put(SCNewYearGlow, c, a, x, y, rx, ry);
    }
    void triangle(double x, double y, double u, double v, double w, double h, Ink c) {
        put(SCNewYearTri, c, 1, x, y, u, v, w, h);
    }

    // Coordinates in a 4 by 6 lettering grid. Each pair is a vertex, spaces lift the pen.
    void letter(const char *path, double x, double y, double sx, double sy, double weight, Ink c) {
        double a = 0, b = 0;
        bool down = false;
        while (*path && path[1]) {
            if (*path == ' ') { ++path; down = false; continue; }
            const double u = x + sx * (*path++ - '0'), v = y + sy * (*path++ - '0');
            if (down) line(a, b, u, v, weight, c);
            a = u; b = v; down = true;
        }
    }
    void heading(int year) {
        const char *words[] = {"0006 4046 0343","062046 1434","06003041423303","06003041423303",
                               "002340 2326",nullptr,"06004640","40000646 0333","0016233640",nullptr,
                               "002340 2326","40000646 0333","062046 1434","06003041423303 2346"};
        for (int i = 0; i < 14; ++i)
            if (words[i]) letter(words[i], 224 + i * 12, 20, 2, 1.72, 1.85, pearl);
        // Each digit shares a four-by-six grid with a baseline at y = 6.
        const char *digits[] = {
            "011030414536160501", "012026 0646", "01103041420646",
            "003041423323 334445361605", "3036 300444",
            "400003334445361605", "30100105163645443303", "004016",
            "011030414233130201 133344453616050413", "4303 0301103041453616"};
        for (int layer = 0; layer < 3; ++layer) {
            const Ink ink = layer == 0 ? 0x8b402b : layer == 1 ? 0xffb04f : 0xfff1b9;
            const double width = layer == 0 ? 10.6 : layer == 1 ? 9 : 5.8;
            const double y = layer == 0 ? 50 : layer == 1 ? 47 : 46;
            for (int i = 0, n = year; i < 4; ++i, n /= 10)
                letter(digits[n % 10], 360 - i * 46, y, 7.5, 7.75, width, ink);
        }
        for (int sign : {-1, 1}) {
            star(306 + sign*112, 71, 7, pearl);
            star(306 + sign*121, 56, 3, gold);
            dot(306 + sign*125, 81, 1.5, mint);
            line(306 + sign*91,25,306 + sign*108,25,1.15,gold);
            dot(306 + sign*113,25,1.4,pearl);
        }
    }

    // Rockets climb into a fan of slowing, gravity-curved comets. The three
    // previous positions give a tapered tail even when sampling a still.
    void bloom(int seed, double x, double y, double radius, double start, Ink ink,
               bool small, bool floating) {
        const double age = 6 * unit((time - start + 0.58) / 6) - 0.58;
        if (age > 1.86) return;
        if (age < 0) {
            const double t = 1 + age / 0.58;
            const double h = floating ? radius : 231 - y;
            for (int i=0;i<8;++i) {
                double k = t - 0.031*i;
                if (k < 0) break;
                double u = x + (x < 306 ? -1 : 1) * 23 * (1-k);
                double v = y + h*(1-k)*(1-0.62*k);
                dot(u,v,1.85-i*.18,i==0 ? pearl : ink,1-i*.12);
                if (!i) glow(u,v,8,8,ink,.45);
            }
            return;
        }
        const double fade = smooth((1.86-age)/1.10);
        const double shock = std::exp(-age*5.0);
        glow(x,y,radius*1.46,radius*1.46,ink,fade*(0.22+shock*.28));
        glow(x,y,radius*.54,radius*.54,pearl,.45*shock);
        Dice rolls{uint32_t(seed*5107)};
        const int total = small ? 24 : 46;
        for (int i = 0; i < total; ++i) {
            const double angle = turn*(i+rolls.next()*.47)/total;
            const double reach = radius*(.78+.31*rolls.next())*(i%3==0 ? .64 : 1.);
            const double vx=reach*std::cos(angle), vy=reach*std::sin(angle);
            const double alpha=smooth((1.37+rolls.next()*.49-age)/.94);
            const double thickness = (small ? 1.2 : 1.8) * (.75+.48*rolls.next());
            if (alpha < .01) continue;
            const double tail=std::min(age, .19 + .24*age);
            double lastX = x, lastY = y;
            for (int n=0;n<=3;++n) {
                const double a = age - tail*n/3;
                const double r = 1-std::exp(-a*2.42);
                const double u = x + vx*r, v = y + vy*r + radius*.24*a*a;
                if (!n) {
                    if (i%4==0) star(u,v,thickness*1.94,pearl,alpha);
                    else dot(u,v,thickness*.88,i%3 ? pearl : ink,alpha);
                } else {
                    line(u,v,lastX,lastY,thickness*(1.13-n*.19),n==1 && i%5==0 ? pearl:ink,
                         alpha*(1.22-n*.30));
                }
                lastX=u;lastY=v;
            }
            if (i%2==0 && age>.19) {
                const double k=age-.19;
                const double r=1-std::exp(-k*2.1);
                dot(x+vx*r,y+vy*r+radius*.40*k*k,thickness*.70,pearl,alpha*.82);
            }
        }
    }
    void fireworks(bool floating) {
        bloom(3,105,104,85,-.72,gold,false,floating);
        bloom(7,506,92,81,-.56,mint,false,floating);
        bloom(9,166,174,49,-.33,rose,true,floating);
        bloom(5,453,166,47,-.86,0xff9d68,true,floating);
        bloom(8,551,141,53,1.10,rose,true,floating);
        bloom(4,140,94,91,1.37,mint,false,floating);
        bloom(11,470,101,91,1.98,gold,false,floating);
        bloom(2,59,158,55,2.62,0xa99bff,true,floating);
        bloom(6,111,89,81,3.44,rose,false,floating);
        bloom(1,528,123,78,3.94,0xffb7ec,false,floating);
    }
    void town() {
        Dice houses{979};
        for (double x=-16; x<612;) {
            const double w=10+houses.next()*19;
            const double roofline=228-13*houses.next();
            const double falloff=std::abs(x-306)/335;
            const double y=roofline-54*falloff*falloff*houses.next();
            const Ink roof=houses.next()>.55 ? 0x39345c:0x282851;
            rect(x,y,w+1,241-y,roof);
            triangle(x-2,y+1,x+w*.5,y-5-w*.26,x+w+2,y+1,roof);
            line(x-1,y,x+w*.5,y-5-w*.26,1.6,0xe6b9ce,.8);
            for (double u=x+4;u<x+w-2;u+=6) {
                for (double v=y+4;v<236;v+=7) {
                    const double light=houses.next();
                    if (light<.33) continue;
                    rect(u,v,2.8,3.6,light>.62 ? pearl:0xffa665,.9);
                }
            }
            x += w;
        }
        // A pair of pointed towers and their little gold finials.
        for (double x:{50.,553.}) {
            const double y=x<306 ? 183:167;
            rect(x-10,y,20,239-y,0x242245);
            triangle(x-14,y,x,y-40,x+14,y,0x191a39);
            triangle(x-14,y,x,y-40,x-2,y,0x8670ae);
            line(x,y-44,x,y-37,1.3,gold);
            dot(x,y-44,2,pearl);
            dot(x,y+10,6,0xffcd85);dot(x,y+10,4,0x382c56);
            line(x,y+7,x,y+10,1.1,pearl);line(x,y+10,x+2,y+11,1.1,pearl);
            for (int i=-1;i<=1;++i) rect(x+4*i-1,y+24,2,12,0xd28871);
        }
        rect(0,235,612,7,0x30254b);
        for (int i=0;i<80;++i) dot(i*7.8,238,1.35,pearl,.80);
    }
    void harbor() {
        Dice water{589};
        wash(241,159,0x384071,0x101d43);
        for(int i=0;i<355;++i) {
            const double x=water.next()*612;
            const double h=water.next(), y=242+71*h;
            Ink c = i%4==0 ? 0xb0cfff:0x9061b7;
            if (std::abs(x-102)<14+24*h || std::abs(x-484)<17+31*h) c=i%2 ? gold:pearl;
            else if (std::abs(x-173)<23 || std::abs(x-547)<20) c=i%2 ? mint:rose;
            const double end=x+1+water.next()*(5+16*h);
            const double alpha=(.28+.55*water.next())*(1-.67*h);
            line(x,y,end,y,.8+1.2*h,c,alpha);
        }
        // Snowy quay, iron railing and two strings of festival bulbs.
        wash(311,89,0xb3cbed,0x73659f);
        rect(0,310,612,4,0xffe7e4);
        glow(306,341,239,83,0xffddc1,.72);
        for(int side:{0,1}) {
            const auto px=[&](double a){return side ? 612-a : a;};
            line(px(0),299,px(159),299,3,0x232244);
            for(int i=0;i<=4;++i) {
                const double x=px(36*i+9);
                line(x,272,x,314,5,0x1b1d3d);
                dot(x,272,4.7,0x2c2855);
                dot(x,270,2.8,0xffe5bc);
            }
            line(px(0),278,px(157),278,5,0x1b1d3d);
            line(px(0),275,px(157),275,2,0xeee3ff);
            for(int i=0;i<17;++i) {
                const double x=px(9+i*9), y=274+15*std::sin(i*pi/16);
                if(i<16) line(x,y,px(18+i*9),274+15*std::sin((i+1)*pi/16),1.15,0x20203c);
                const Ink c=palette[(i+side*2)%5];
                glow(x,y+4.7,9,9,c,.49);
                dot(x,y+4.7,2.45,c);dot(x,y+4,1.15,pearl);
            }
        }
        Dice flakes{618};
        for(int i=0;i<80;++i) {
            const double x=612*flakes.next();
            const double y=318+81*flakes.next();
            if(x>146 && x<466)continue;
            if(i%4==0) star(x,y,2.2+.85*flakes.next(),0xffffff,.78);
            else put(SCNewYearDisc,0xe5eaff,.50,x,y,1+3.5*flakes.next(),1.15);
        }
    }
    void scene(int year) {
        wash(0,400,0x0f1338,0x543d91);
        wash(79,167,0x1d1b4a,0xd36c91);
        glow(306,240,280,115,0xffb079,.7);
        glow(306,38,144,107,0x6851ae,.38);
        Dice sky{774};
        for(int i=0;i<117;++i) {
            const double x=sky.next()*612;
            const double y=sky.next()*213;
            if (x>181 && x<431 && y<109) continue;
            if(i%7) dot(x,y,.45+sky.next()*.76,pearl,.61);
            else star(x,y,1.6+sky.next()*2,pearl,.85);
        }
        fireworks(false);
        town();
        harbor();
        heading(year);
    }
};
} // namespace

int32_t sc_new_year_number(int32_t year,int32_t month) {
    return std::clamp(year, 1, 9999) + (month==12 && year>0 && year<9999 ? 1 : 0);
}
int32_t sc_new_year_draw(SCNewYearMark *dest, int32_t capacity, double seconds, int32_t year, int32_t burstOnly) {
    if (!dest || capacity<=0) return 0;
    const double t = std::isfinite(seconds) ? std::fmod(seconds,double(SCNewYearSeconds)) : 0.;
    Print frame{dest,std::min(capacity,int32_t(SCNewYearLimit)),t};
    if (burstOnly) frame.fireworks(true);
    else frame.scene(std::clamp(year,1,9999));
    return frame.count;
}
