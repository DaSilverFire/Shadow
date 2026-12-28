// At home. Windows counterpart of PetRoom.swift and RoomDetails.swift.
// Draw on a DPI-sized offscreen canvas only when the room actually changes.
#include "Home.hpp"

namespace win {
namespace {
Colour rgb(unsigned n, double a = 1) {
    return {float(n >> 16 & 255) / 255, float(n >> 8 & 255) / 255, float(n & 255) / 255, float(a)};
}
using Matrix = D2D1::Matrix3x2F;

struct Painter {
    Ui &u;
    const int scene;
    const bool night;
    unsigned tone(unsigned day, unsigned evening) const { return night ? evening : day; }
    template <class F>
    void at(double x, double y, double s, F f, double angle = 0, bool mirror = false) {
        Matrix before;
        auto *pen = u.studio.pen();
        pen->GetTransform(&before);
        const auto m = Matrix::Scale(float(mirror ? -s : s), float(s)) *
                       Matrix::Rotation(float(angle * 180 / pi)) *
                       Matrix::Translation(float(x), float(y));
        pen->SetTransform(m * before);
        f();
        pen->SetTransform(before);
    }
    void rect(double x, double y, double w, double h, double radius, unsigned n, double opacity = 1) {
        u.fill({x, y, w, h}, rgb(n, opacity), radius);
    }
    void oval(double x, double y, double w, double h, unsigned n, double opacity = 1) {
        u.oval({x, y}, w, h, rgb(n, opacity));
    }
    // Store fading colors in premultiplied BGRA just like the portraits. Some
    // Direct2D backends otherwise add the RGB of completely transparent stops.
    template <class Sample> void fade(Box b, int w, int h, Sample pixel) {
        vector<uint8_t> data(size_t(w * h) * 4);
        auto *dst = data.data();
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const auto c = pixel(x, y);
                for (float v : {c.b, c.g, c.r, 1.f})
                    *dst++ = uint8_t(std::lround(255 * c.a * v));
            }
        const auto how = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        Ref<ID2D1Bitmap1> picture;
        if (SUCCEEDED(u.studio.pen()->CreateBitmap({UINT(w), UINT(h)}, data.data(), UINT(w * 4), &how,
                                                   picture.put())))
            u.picture(picture.get(), b);
    }
    void veil(Box b, Colour from, Colour to, bool down) {
        fade(b, down ? 2 : 128, down ? 128 : 2,
             [=](int x, int y) { return mix(from, to, (down ? y : x) / 127.); });
    }
    void glow(double x, double y, double r, unsigned n, double alpha) {
        const int side = r > 80 ? 168 : r > 20 ? 64 : 32;
        fade({x - r, y - r, 2 * r, 2 * r}, side, side, [=](int x, int y) {
            const double distance = std::hypot(2. * x / (side - 1) - 1, 2. * y / (side - 1) - 1);
            return rgb(n, alpha * std::max(0., 1 - distance));
        });
    }
    void star(double x, double y, double r) {
        u.shape({{x, y - r},
                 {x + .22 * r, y - .24 * r},
                 {x + .8 * r, y},
                 {x + .22 * r, y + .24 * r},
                 {x, y + r},
                 {x - .22 * r, y + .24 * r},
                 {x - .8 * r, y},
                 {x - .22 * r, y - .24 * r}},
                rgb(0xffe186));
    }
    void plant() {
        oval(0, 1, 39, 6, 0x381c31, .2);
        for (int i = 0; i < 9; ++i) {
            const double v = 66 + (i * 29) % 39;
            at(
                0, -29, 1,
                [&] {
                    u.line({{0, 0}, {1, -.8 * v}}, rgb(tone(0x326452, 0x2e4859)), 3);
                    oval(1, -.65 * v, 11.8, .31 * v,
                         tone(i % 2 ? 0x639a65 : 0x428978, i % 2 ? 0x527375 : 0x366168));
                    u.line({{0, -.46 * v}, {1, -.86 * v}}, rgb(0xbcdb8a, .43), 1.6);
                },
                (i - 4) * .2765);
        }
        u.shape({{-27, -42}, {27, -42}, {20, -4}, {14, 0}, {-14, 0}, {-20, -4}},
                rgb(tone(0xb9583a, 0x70415c)));
        u.shape({{-25, -41}, {21, -41}, {14, -6}, {7, -3}, {-15, -3}, {-19, -8}},
                rgb(tone(0xe77447, 0xae6664)));
        rect(-30, -46, 60, 12, 4, tone(0xef9265, 0xc78579));
        rect(-16, -27, 33, 3, 1.5, 0xffd799);
        rect(-12, -20, 25, 2.5, 1.25, 0xffd799);
    }
    void books() {
        oval(0, 0, 50, 6, 0x331e34, .19);
        const unsigned shades[] = {tone(0x378885, 0x5e777c), tone(0xc55b45, 0x994d58),
                                   tone(0xe7a242, 0xd69452)};
        for (int i = 0; i < 3; ++i) {
            const double x = i == 0 ? -36 : i == 1 ? -28 : -32;
            const double y = -11 - i * 11, w = i == 0 ? 72 : i == 1 ? 63 : 60;
            rect(x, y, w, 12, 4, shades[i]);
            rect(x + 12, y + 2, w - 12, 8, 2, tone(0xffedc1, 0xe9c5a0));
            rect(x + 14, y + 4, w - 17, 1, .5, shades[i], .41);
            rect(x + 5, y + 2, 2, 8, 1, 0xffdea0, .8);
        }
        at(-2, -34, .46, [&] { plant(); }, .04);
    }
    void shelf() {
        const auto wood = tone(0xa9613d, 0x352843);
        rect(-100, 5, 200, 10, 4, 0x341f33, .18);
        for (double x : {-65., 65.})
            rect(x, 7, 10, 21, 4, wood);
        rect(-96, -1, 192, 12, 5, wood);
        rect(-96, -3, 192, 7, 3, tone(0xe19b62, 0xbd8270));
        int i = 0;
        for (unsigned n : {0xd6674c, 0x438782, 0xfcbe53, 0x8180ab}) {
            const double v = 32 + (i * 7) % 17;
            at(
                -73 + i * 14, -4, 1,
                [&] {
                    rect(-6, -v, 12, v, 2, n);
                    rect(-5, -v + 6, 10, 2, 1, 0xffefc9, .68);
                    rect(-5, -6, 10, 2, 1, 0xffefc9, .68);
                },
                i == 3 ? -.25 : 0);
            ++i;
        }
        at(24, -5, .65, [&] { plant(); });
        oval(64, -19, 17, 17, wood);
        oval(64, -19, 14, 14, tone(0xffffde, 0xffca78));
        u.line({{64, -28}, {64, -19}, {71, -16}}, rgb(0x432635), 2.4);
        oval(64, -19, 2, 2, 0x432635);
    }
    void mat() {
        const auto trim = tone(0xffecbb, 0xf6c398);
        oval(0, 7, 203, 61, 0x31142a, .25);
        oval(0, 4, 201, 61, tone(0xb85b3c, 0x753f57));
        oval(0, 0, 201, 61, tone(0xdd7648, 0xb67370));
        oval(0, 0, 197, 59, trim);
        oval(0, 0, 192, 56, tone(0xe68c59, 0xb56569));
        u.oval(
            {0, 0}, 175, 48,
            with(mix(night ? Tone{.60, .32, .43} : Tone{.97, .53, .38}, u.look.eye, night ? .18 : .37)));
        for (int i = 0; i < 72; ++i) {
            const double t = pi * i / 36, x = std::cos(t), y = std::sin(t);
            at(
                184 * x, 52.1 * y, 1, [&] { rect(-3.5, -1.2, 7, 2.4, 1.2, trim, .94); },
                std::atan2(52.1 * x, -184 * y));
        }
        for (double x : {-148., 148.})
            at(
                x, 3, .85,
                [&] {
                    oval(0, 3, 9.8, 6, trim, .6);
                    for (int j = 0; j < 4; ++j)
                        oval(-10.5 + 7 * j, j == 0 || j == 3 ? -5 : -10, 2.7, 3.9, trim, .6);
                },
                -.18);
    }
    void curtains() {
        rect(90, -184, 73, 6, 3, tone(0xb27144, 0x854858));
        oval(162, -181, 6, 6, tone(0xd79754, 0xecaf69));
        const auto fold = [&](double x, double w, unsigned n) {
            vector<Spot> p{{x, -179}};
            const auto curve = [&](Spot b, Spot end) {
                const Spot a = p.back();
                for (int i = 1; i <= 16; ++i) {
                    const double t = i / 16., q = 1 - t;
                    p.push_back({q * q * a.x + 2 * q * t * b.x + t * t * end.x,
                                 q * q * a.y + 2 * q * t * b.y + t * t * end.y});
                }
            };
            curve({x - 5, -112}, {132 + (x - 94) * .20, -66});
            curve({x + 17, -45}, {x + 14, -6});
            curve({x + 22, 2}, {x + w, -6});
            p.push_back({x + w, -179});
            u.shape(p, rgb(n));
        };
        fold(96, 58, tone(0xb74f3e, 0x663952));
        fold(99, 51, tone(0xf49362, 0x9d5572));
        fold(109, 31, tone(0xffb478, 0xbe7780));
        fold(117, 25, tone(0xf49362, 0x9d5572));
        rect(128, -70, 30, 9, 4.5, 0xffcd70);
        rect(129, -69, 27, 3, 1.5, 0xffecab);
        u.line({{156, -64}, {159, -52}, {158, -47}}, rgb(0xf7be53), 2.2);
        oval(158, -46, 3.3, 5, 0xfed889);
        vector<Spot> cord;
        for (int i = 0; i <= 20; ++i) {
            const double t = i / 20.;
            cord.push_back({32 + t * 204, -225 + 55 * t + std::sin(t * pi) * 23});
        }
        u.line(cord, rgb(tone(0xae6748, 0x2c2139), .82), 1.7);
        for (int i : {2, 5, 8, 11, 14, 17, 20}) {
            const auto p = cord[i];
            u.line({p, {p.x, p.y + 5}}, rgb(tone(0xac6947, 0x2c2139)), 2.2);
            if (night)
                glow(p.x, p.y + 9, 17, 0xffbf55, .6);
            if (i == 5 || i == 14)
                star(p.x, p.y + 10, 8);
            else
                oval(p.x, p.y + 9, 3.5, 4.7, tone(0xfff6cb, 0xffdf81));
        }
    }
    void outside() {
        for (int j = 0; j < 2; ++j)
            for (int i = -2; i <= 2; ++i)
                oval(i * 124 + j * 61, (j ? -20 : -29) + 18 * std::cos(i * 1.4 + j), 99, 57,
                     j ? tone(0x6f9b85, 0x514d77) : tone(0x80b8ab, 0x625b8c));
        if (scene == 2) {
            u.blend({-120, -78, 240, 78}, rgb(tone(0x4eabc7, 0x3a4e79)), rgb(tone(0x98e0d9, 0x576d9a)),
                    true);
            for (int i = 0; i < 20; ++i)
                rect((i * 69) % 222 - 103, -76 + i * 3, 23, 1.6, .8, 0xffedce, .49);
            u.shape({{76, -71}, {115, -71}, {106, -64}, {83, -64}}, rgb(tone(0xb25a39, 0x803854)));
            u.shape({{90, -73}, {90, -110}, {73, -73}}, rgb(0xffe3af));
            u.shape({{93, -73}, {93, -107}, {109, -73}}, rgb(0xd36756));
            return;
        }
        for (int i = 0; i < 11; ++i) {
            const double x = i * 28 - 140, y = -50 - (i * 41) % 37;
            const auto forest = tone(i % 2 ? 0x649d75 : 0x528b6e, i % 2 ? 0x42476c : 0x35395f);
            if (scene == 1) {
                oval(x, y, 28, 24, forest);
                oval(x - 8, y - 12, 15, 17, forest);
                for (int j = 0; j < 3; ++j)
                    oval(x - 13 + 11 * j, y + (j ? -6 : 2), 3.6, 4.2, tone(0xe66844, 0xc76157));
            } else
                u.shape({{x - 23, y + 32}, {x, y - 31}, {x + 23, y + 32}}, rgb(forest));
            rect(x - 2, y + 17, 4, 30, 2, 0x725057);
        }
        oval(0, 0, 200, 53, tone(0x89b575, 0x354562));
        if (!scene)
            for (double x : {-86., 13., 99.}) {
                rect(x - 17, -68, 34, 30, 2, tone(0xffcc90, 0x9d6571));
                u.shape({{x - 23, -68}, {x, -89}, {x + 23, -68}}, rgb(tone(0xbf614a, 0x633f5f)));
                for (double dx : {-10., 4.})
                    rect(x + dx, -61, 7, 9, 1, tone(0x845550, 0xffd57a));
            }
    }
    void bay() {
        const auto shade = tone(0xa75d41, 0x36213b), trim = tone(0xfff7dd, 0xf2b780),
                   frame = tone(0xebbc80, 0xa36659);
        const auto arch = [&](double inset, unsigned n) {
            const double r = 135 - inset;
            // Only the dome is round. The straight sides run down to the sill.
            u.clip({-r, -96 - r, 2 * r, r + 2});
            oval(0, -95, r, r, n);
            u.unclip();
            rect(-r, -95, 2 * r, 95 - inset, 0, n);
        };
        at(0, 5, 1, [&] { arch(-3, shade); });
        arch(-2, frame);
        arch(1, trim);
        arch(9, frame);
        arch(13, shade);
        const auto sky = tone(0x7ac9f3, 0x212447), sea = tone(0xfceacb, 0x71649b);
        arch(16, sky);
        const auto mid = mix(rgb(sky), rgb(sea), .55);
        // Fill the dome with a vertical gradient, keeping the lower view separately clipped.
        vector<Spot> dome;
        for (int j = 0; j <= 64; ++j) {
            const double a = j * pi / 64;
            dome.push_back({-119 * std::cos(a), -95 - 119 * std::sin(a)});
        }
        u.wash(dome, -214, -95, rgb(sky), mid);
        u.clip({-119, -95, 238, 79});
        u.blend({-119, -95, 238, 80}, mid, rgb(sea), true);
        outside();
        u.unclip();
        const auto cloud = [&](double x, double y, double s) {
            at(x, y, s, [&] {
                const auto n = tone(0xfffaf0, 0x8577a9);
                oval(10, 1, 43, 9, n);
                oval(0, -9, 21, 18, n);
                oval(22, -8, 16, 12, n);
                oval(-24, -5, 13, 9, n);
            });
        };
        if (night)
            for (int i = 0; i < 16; ++i) {
                const double x = std::fmod(i * 47.39, 225) - 118, y = -204 + std::fmod(i * 23.78, 145);
                if (std::hypot(x, std::min(0., y + 95)) > 114)
                    continue;
                if (i % 5 == 0)
                    star(x, y, 3.3);
                else
                    oval(x, y, 1.1, 1.1, 0xffedcf, .75);
            }
        cloud(-61, -157, .63);
        if (!night)
            cloud(84, -123, .56);
        glow(44, -165, 50, 0xffefbe, .36);
        oval(44, -165, 30.4, 30.4, 0xfff4ca, .13);
        oval(44, -165, 23.37, 23.37, 0xfff4ca, .21);
        oval(44, -165, 19, 19, 0xfff6c8);
        if (night) {
            oval(37.92, -159.68, 4.37, 4.37, 0xe5ce9f, .56);
            oval(46.47, -157.4, 2.28, 2.28, 0xe5ce9f, .56);
            oval(50.08, -173.17, 3.04, 3.04, 0xe5ce9f, .56);
        }
        u.shape({{28, -210}, {46, -204}, {-67, -16}, {-91, -16}}, rgb(0xffffff, .07));
        u.shape({{56, -198}, {62, -195}, {-51, -16}, {-57, -16}}, rgb(0xffffff, .1));
        for (double x : {-70., 70.}) {
            rect(x - 4, -193, 8, 177, 2, frame);
            rect(x - 3, -193, 4.2, 177, 1, trim);
        }
        rect(-119, -116, 238, 8, 0, frame);
        rect(-119, -116, 238, 4, 0, trim);
        rect(-147, -7, 294, 20, 6, shade);
        rect(-148, -11, 296, 13, 6, frame);
        rect(-148, -11, 296, 6, 3, trim);
        for (bool mirror : {false, true})
            at(0, 0, 1, [&] { curtains(); }, 0, mirror);
    }

    void seat(double w, double h, double x, double y, bool home) {
        const double horizon = y - 112;
        const auto wood = tone(0xac6448, 0x261c36);
        const auto solid = u.look.page();
        u.blend({0, 0, w, horizon + 2}, rgb(tone(0xffecd2, 0x382b46)), rgb(tone(0xf8d1a4, 0x594153)),
                true);
        for (double dx = x - 560; dx < std::min(w + 46, x + 560); dx += 42)
            rect(dx, 0, 20, horizon, 0, 0xfff5d6, night ? .027 : .13);
        glow(x, horizon - 131, 274, tone(0xfff2ba, 0xdf8c78), night ? .2 : .42);
        u.blend({0, horizon, w, h - horizon}, rgb(tone(0xc9825c, 0x4f374c)),
                rgb(tone(0xffd799, 0x98706e)), true);
        double level = horizon, gap = 20, stagger = -38;
        while (level < h) {
            u.line({{0, level}, {w, level}}, rgb(wood, .45), 1.35);
            u.line({{0, level + 1.5}, {w, level + 1.5}}, rgb(0xffecbc, night ? .09 : .37), 1);
            for (double dx = x - 470 + stagger; dx < x + 487; dx += 153) {
                u.line({{dx, level}, {dx + (dx - x) * .044, level + gap}}, rgb(wood, .31), 1.4);
                rect(dx + 16, level + gap * .38, 42, 1.8, .9, wood, .12);
                rect(dx + 48, level + gap * .60, 14, 1.4, .7, wood, .13);
            }
            level += gap;
            gap *= 1.22;
            stagger = -stagger;
        }
        rect(0, horizon - 15, w, 18, 1, wood);
        rect(0, horizon - 15, w, 13, 1, tone(0xffe3be, 0x986f79));
        rect(0, horizon - 16, w, 3, 1, tone(0xfff5d7, 0xcb9383));
        rect(0, horizon + 3, w, 6, 0, wood, .15);
        at(x, horizon - 42, 1, [&] { bay(); });
        for (double dx : {-87., 0., 87.})
            u.shape({{x + dx - 26, horizon + 3},
                     {x + dx + 27, horizon + 3},
                     {x + dx - 2, y + 10},
                     {x + dx - 86, y + 10}},
                    rgb(tone(0xfff5c2, 0xcdc7ff), night ? .09 : .3));
        at(x + 188, horizon + 15, .9, [&] { plant(); });
        at(x - 175, horizon + 21, .91, [&] { books(); });
        at(x, y - 13, 1, [&] { mat(); });
        const auto empty = with(u.look.ground(), 0);
        if (home) {
            u.fill({0, 0, x - 255, h}, solid);
            veil({x - 255, 0, 42.3, h}, solid, with(u.look.ground(), .92), false);
            veil({x - 212.7, 0, 98.7, h}, with(u.look.ground(), .92), empty, false);
            const double fade = std::max(68., y - 375);
            veil({0, 0, w, fade * .58}, solid, with(u.look.ground(), .94), true);
            veil({0, fade * .58, w, fade * .42}, with(u.look.ground(), .94), empty, true);
        } else {
            const double top = std::max(1., y - 414);
            u.fill({0, 0, w, top}, solid);
            veil({0, top, w, 67}, solid, empty, true);
            veil({0, y + 29, w, 76}, empty, solid, true);
            u.fill({0, y + 105, w, h - y - 105}, solid);
        }
    }
    void desk(double w, double h) {
        const double k = std::min((h - 16) / 244, w / 655);
        u.blend({0, 0, w, h}, rgb(tone(0xffecd2, 0x483552)), rgb(tone(0xf7cb96, 0x705166)), true);
        for (double x = 0; x < w; x += 25)
            rect(x, 0, 11, h, 0, 0xffeac6, night ? .038 : .19);
        at(w * .694, h - 18, k, [&] { bay(); });
        at(w - 23, h - 8, .49, [&] { plant(); });
        const auto page = u.look.card();
        u.fill({0, 0, w * .3, h}, page);
        veil({w * .30, 0, w * .26, h}, page, {page.r, page.g, page.b, 0}, false);
        rect(0, h - 9, w, 9, 0, tone(0xb8774f, 0x8b5361));
        rect(0, h - 10, w, 5, 0, tone(0xffd18c, 0xd48b6d));
    }
    void wall(double w, double h, double side) {
        if (side < 92)
            return;
        const auto shade = tone(0xc07846, 0xeebbf1);
        const double k = std::min(1., (side - 22) / 182);
        for (double x = 7; x < side - 4; x += 31) {
            const double a = (1 - x / side) * .045;
            rect(x, 0, 15, h, 0, shade, a);
            rect(w - x - 15, 0, 15, h, 0, shade, a);
        }
        at(side * .5, h * .48, k, [&] { books(); });
        at(w - side * .5, h * .52, k * .81, [&] { shelf(); });
    }
    // Cut the four corners in the cache, without clipping the animated tail.
    void corners(double w, double h, double radius, bool topOnly) {
        if (radius <= 0)
            return;
        const double r = std::min({radius, w * .5, h * .5});
        for (double dx : {-1., 1.})
            for (double dy : {-1., 1.}) {
                if (topOnly && dy > 0)
                    continue;
                const Spot p{dx < 0 ? 0. : w, dy < 0 ? 0. : h};
                vector<Spot> points{p};
                for (int i = 0; i <= 24; ++i) {
                    const double a = pi * .5 * i / 24;
                    points.push_back(
                        {p.x - dx * r * (1 - std::cos(a)), p.y - dy * r * (1 - std::sin(a))});
                }
                u.shape(points, u.look.page());
            }
    }
};
} // namespace

void Home::paint(Ui &u, Space space, Box b, int scene, Spot center, double scale, double radius) {
    if (b.w <= 0 || b.h <= 0 || scale <= 0)
        return;
    // Cap backing memory on large displays. Keep a single current surface, not a gallery of old sizes.
    const double density =
        std::min({std::max(2., u.k), 4096. / b.w, 4096. / b.h, std::sqrt(9000000. / (b.w * b.h))});
    const Size pixels{std::max(1, int(std::ceil(b.w * density))),
                      std::max(1, int(std::ceil(b.h * density)))};
    const Key key{space,    pixels, scene,  u.look.dark, center.x,
                  center.y, scale,  radius, density,     u.look.eye};
    if (!layer || !(last == key)) {
        u.lift();
        if (!layer || layer->size != pixels)
            layer = u.studio.canvas(pixels);
        if (layer) {
            u.studio.clear(*layer);
            Ui ink(u.studio);
            ink.begin(*layer, density * scale, u.now, u.look);
            Painter p{ink, scene, u.look.dark};
            const double w = pixels.wide / (density * scale), h = pixels.high / (density * scale);
            if (space != Album)
                ink.fill({0, 0, w, h}, u.look.page());
            switch (space) {
            case Album: {
                const double k = std::min(w / 206, h / 121);
                p.at(w * .5, h - 30 * k, k, [&] { p.shelf(); });
                break;
            }
            case Wall:
                p.wall(w, h, center.x);
                break;
            case Desk:
                p.desk(w, h);
                break;
            default:
                p.seat(w, h, center.x / scale, center.y / scale, space == Seat);
                break;
            }
            p.corners(w, h, radius / scale, space == Desk);
            if (!ink.end())
                layer.reset();
            last = key;
            ++draws;
        }
        u.lower();
    }
    if (layer)
        u.picture(layer->page.get(), b);
}
} // namespace win
