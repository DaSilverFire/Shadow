#include "WanderArt.hpp"
#include "PaperArch.hpp"
#include "PaperBounds.hpp"
#include "Toys.hpp"

namespace win {
namespace {
constexpr Tone dark{.095, .063, .153};
constexpr Tone day{1., .958, .774};
constexpr double circle = 6.283185307179586;
// The lighting program requires five float4 parameters followed by the
// same 64 cover rectangles for the back and front passes.
static_assert(offsetof(Studio::Paper, windows) == 5 * 16 && sizeof(Studio::Paper) == 69 * 16);
void dust(Ui &u, Spot center, double size, double amount) {
    if (amount < .005)
        return;
    for (int n = 0; n < 6; ++n) {
        const double a = circle * n / 6 + .31;
        const Spot m{center.x + std::cos(a) * size * (.28 - .11 * amount), center.y + std::sin(a) * size * (.24 - .08 * amount)};
        u.line({m, {m.x + std::cos(a) * size * .064, m.y + std::sin(a) * size * .064}}, with(dark, amount * .42), std::max(1.7, size * .04));
        u.line({m, {m.x + std::cos(a) * size * .064, m.y + std::sin(a) * size * .064}}, with(day, amount), std::max(1., size * .021));
    }
}
// The body passes between the two cardboard flaps. Foot shadows belong
// below the animal, even when the toy itself is above the paw.
Spot play(Ui &u, const Wander::Frame &f, const Cat &pet, const SCPortrait &pose, Spot root, Box clip,
          bool front) {
    if (f.play <= 0)
        return root;
    using enum ToyArt::Piece;
    const auto &art = ToyArt::get(u);
    const auto family = pet.movement();
    const double a = f.play, t = f.elapsed, k = f.size / (108 * u.k), dir = f.direction;
    const auto prop = sc_roam_prop(f, &pose, 0);
    Spot pos = root + Spot{prop.offset.x / u.k, prop.offset.y / u.k};
    const double border = std::min(.48 * clip.w, (f.item == SCRoamBox       ? 82.
                                                  : f.item == SCRoamBubbles ? 62.
                                                                            : 24.) *
                                                     k);
    pos.x = std::clamp(pos.x, clip.x + border, clip.right() - border);
    pos.y = std::clamp(pos.y, clip.y + std::min(clip.h * .48, border),
                       clip.bottom() - std::min(clip.h * .48, 17 * k));
    const auto put = [&](int sprite, Spot center, double size, double wide = 1, double turn = 0,
                         double opacity = 1) {
        u.place(art[sprite], center, k * size, wide, turn, a * opacity);
    };
    if (f.item == SCRoamBox) {
        const double tilt = .045 * std::sin(20 * t) * f.contact, scale = .88 + .12 * a;
        if (!front) {
            put(Shade, pos, 1.8);
            put(BoxBack, pos, scale, 1, tilt);
        }
        if (front == (t > 1 && t < 4.07))
            put(BoxFront, pos, scale, 1, tilt);
    } else if (!front) {
        if (f.item == SCRoamBall)
            put(Shade, pos + Spot{0, 14 * k + f.arc / u.k}, .55, 1, 0, 1. / (1. + 7 * f.arc / f.size));
        if (f.item == SCRoamFood)
            put(Shade, pos, .49);
        if (f.item == SCRoamMouse)
            put(Shade, pos + Spot{0, 12 * k}, .68);
        if (f.item == SCRoamLaser)
            put(Dot, pos, 1 + .08 * f.beat);
    } else
        switch (f.item) {
        case SCRoamBall:
            put(ToyArt::ball(family), pos, .76, 1, f.beat);
            break;
        case SCRoamFood:
            put(ToyArt::treat(family) + std::clamp(int(f.beat * 3), 0, 2),
                pos + Spot{k * std::sin(t * 16) * f.beat, -4 * k}, .92, -dir);
            break;
        case SCRoamBubbles:
            for (int i = 0; i < 3; ++i) {
                const auto bubble = sc_roam_prop(f, &pose, i);
                Spot center = root + Spot{bubble.offset.x / u.k, bubble.offset.y / u.k};
                const double inset = std::min({18 * k, .48 * clip.w, .48 * clip.h});
                center.x = std::clamp(center.x, clip.x + inset, clip.right() - inset);
                center.y = std::clamp(center.y, clip.y + inset, clip.bottom() - inset);
                put(Bubble, center, (.78 - i * .11) * bubble.scale, 1, 0, bubble.opacity);
                if (bubble.spark > 0) put(Spark, center, .68, 1, 0, bubble.spark);
            }
            break;
        case SCRoamMouse:
            u.place(art.mouse(f.beat), pos, .72 * k, -dir, prop.twist, a);
            break;
        case SCRoamFeather:
            put(Feather, pos, .82, dir, prop.twist);
            break;
        case SCRoamButterfly:
            for (int side : {-1, 1})
                put(Wing, pos, 1, side * (.23 + std::abs(f.beat) * .72));
            put(Body, pos, 1);
            break;
        default:
            break;
        }
    return pos;
}
// A low ridge with two soft peaks moves under the wallpaper. Its translucent
// highlights and shadows shade the existing background without reading it.
void bulge(Ui &u, Spot p, double size, double amount, const SCRoamPaper &motion) {
    if (amount <= .002)
        return;
    const double step = std::sin(motion.tread);
    p.x += size * motion.pressureX;
    p.y += size * (motion.pressureY + .023 * step - .21);
    const double width = size * .43 * (1. + .116 * step), height = size * .152 * (1. - .076 * step);
    for (int i = 0; i < 10; ++i) {
        const double q = i / 9.;
        u.oval(p + Spot{.06 * size, (.064 + .035 * q) * size}, width * (.76 + q * .53), height * (.71 + .44 * q),
               with(dark, .024 * amount));
    }
    for (int i = 0; i < 9; ++i) {
        const double q = i / 8.;
        vector<Spot> shade;
        for (int j = 0; j <= 32; ++j) {
            const double x = j / 16. - 1, arch = std::max(0., 1 - x * x);
            const auto peak = [&](double at) {
                const double d = (x - at) * 4.5;
                return 1 / ((1 + d * d) * (1 + d * d));
            };
            const double ears = .53 * peak(-.36 + step * .025) + .48 * peak(.36 + step * .025);
            shade.push_back({p.x + width * (x * (1.08 - q * .52) - .086 * q),
                             p.y - height * arch * (.88 + ears) * (1. - .22 * q)});
        }
        for (int j = 16; j >= 0; --j) {
            const double x = j / 8. - 1;
            shade.push_back({p.x + width * (x * (1.08 - q * .52) - .086 * q),
                             p.y + height * (1 - x * x) * (.88 - q * 1.22)});
        }
        u.shape(shade, with(white, .037 * amount));
    }
    // Two very short creases trail the moving lump.
    for (int i : {-1, 1}) {
        vector<Spot> crease;
        for (int j = 0; j <= 7; ++j) {
            const double v = j / 7.;
            crease.push_back({p.x - motion.heading * width * (.76 + .63 * v),
                              p.y + i * height * (.7 + .21 * v - .71 * v * v)});
        }
        u.line(crease, with(i < 0 ? white : dark, amount * .14), std::max(.8, .012 * size));
    }
}

// Direct2D fallback for drivers without the optional relief shader. Keep
// the same bottom pin, opening, lifted crease and order as the lit passes.
struct PaperEdge {
    Spot corner;
    double side, size, lift, reach, sink;
    bool entry;
    Spot point(double d, double v) const {
        return {corner.x - side * size * d, corner.y - size * v};
    }
    vector<Spot> contour(double level) const {
        vector<Spot> line;
        line.reserve(33);
        for (int i = 0; i <= 32; ++i) {
            const double s = i / 32., t = std::min(1., s * 1.24);
            const double lip = lift * (1. - s) * (1.17 - .24 * s);
            const double top = lift * std::min(1.17 - .17 * t * t, (1. - s) * 5.166667);
            line.push_back(point(reach * 1.24 * s, lip + (top - lip) * level));
        }
        return line;
    }
    void canopy(Ui &u, bool front) const {
        const PaperArch arch{reach, lift, sink};
        const auto span = arch.span();
        if (span <= .001)
            return;
        const auto rim = [&](double d, double k) {
            const auto at = arch.at(d);
            return point(d, at.height + k * at.thickness);
        };
        if (!front) {
            vector<Spot> opening{corner};
            for (int i = 0; i <= 40; ++i)
                opening.push_back(rim(span * i / 40., 0.));
            u.shape(opening, with(dark, .97 * ramp(0., 1.7, lift * size * u.k)));
        }
        // The roll is drawn behind the reaching paw until the head goes
        // under the overhang. Its shadow travels towards the tail.
        constexpr Tone paper{.961, .911, .828}, shadow{.313, .242, .263};
        for (int i = 0; i < 40; ++i) {
            const auto d = span * (i + .5) / 40.;
            const auto alpha = (front ? arch.shelter(d) : 1.) * ramp(0., .046, arch.at(d).height) *
                               ramp(0., 1.7, arch.at(d).thickness * size * u.k);
            if (alpha < .001) continue;
            const double a = span * i / 40., b = span * (i + 1) / 40.;
            u.shape({rim(a, 0), rim(b, 0), rim(b, 1), rim(a, 1)}, with(paper, alpha));
            u.shape({rim(a, 0), rim(b, 0), rim(b, .28), rim(a, .28)}, with(shadow, .88 * alpha));
        }
    }
    void paint(Ui &u, bool front) const {
        if (lift <= .001)
            return;
        if (entry) {
            canopy(u, front);
            return;
        }
        if (reach <= .001)
            return;
        auto seam = contour(0);
        const double alpha = std::min(1., lift * size * u.k * .46);
        if (!front) {
            auto pocket = seam;
            pocket.push_back(corner);
            u.shape(pocket, with(dark, .97 * alpha));
        }
        if (alpha < .001)
            return;
        constexpr Tone ivory{1., .971, .867}, underside{.633, .58, .583};
        for (int i = 0; i <= 7; ++i) {
            const double k = 1. - i / 8.;
            auto fold = contour(k);
            fold.insert(fold.end(), seam.rbegin(), seam.rend());
            u.shape(fold, with(mix(underside, ivory, ramp(.05, .8, k)), alpha));
        }
        u.line(seam, with(white, .94 * alpha), std::max(.8, size * .009));
    }
    // Last resort when the driver rejects both optional shaders. A
    // single offscreen pose is clipped in narrow columns along the same
    // curve. No screen readback or repeated skinning is needed.
    void crawl(Ui &u, const Studio::Canvas &pet, Box bounds) const {
        const PaperArch arch{reach, lift, sink};
        const auto show = [&](double a, double b, double y, double h, double opacity) {
            if (h <= 0 || opacity <= 0 || a >= b) return;
            u.clip({corner.x - side * (side < 0 ? a : b), y, b - a, h});
            u.picture(pet.page.get(), bounds, opacity);
            u.unclip();
        };
        const double width = std::min(bounds.w, size * (arch.depth() + .08));
        const int n = std::clamp(int(std::ceil(width * u.k)), 1, 96);
        for (int i = 0; i < n; ++i) {
            const double a = width * i / n, b = width * (i + 1) / n, d = (a + b) / (2. * size);
            const double height = size * arch.at(d).height, under = arch.shelter(d);
            show(a, b, bounds.y, bounds.h - height, 1. - under);
            show(a, b, corner.y - height, height, 1. - .44 * under);
        }
        show(width, bounds.w, bounds.y, bounds.h, 1.);
    }
    // The far corner still opens around the side on the return trip.
    RECT crop(RECT r, double scale) const {
        const LONG end = LONG(std::round((corner.x - side * size * reach * 1.24) * scale));
        if (side < 0) r.left = std::max(r.left, end);
        else r.right = std::min(r.right, end);
        r.bottom = std::min(r.bottom, LONG(std::round(corner.y * scale)));
        return r;
    }
};
} // namespace

SCOutput poseWander(SCCompanion *engine, const Wander::Frame &f, SCOptions opt, double t, SCPortrait &pose) {
    return sc_roam_pose(engine, f, opt, t, &pose);
}

Studio::Paper paperLayers(const Wander::Frame &f, const SCRoamPaper &motion, Spot p, double scale) {
    // An explicit cover clips individual pixels. Applying the planner's
    // global fade as well would hide the part still outside the window.
    const double amount = f.move == Wander::Under && f.cover ? 1 : f.ripple;
    Studio::Paper r{
        {float(p.x * scale), float(p.y * scale), float(f.size), float(std::fmod(f.age, 4096.))},
        {0, float(amount), float(f.sink), f.move == Wander::Emerge ? 1.f : 0.f},
        {},
        {float(motion.curl), f.direction < 0 ? -1.f : 1.f, 0, 0},
        {float(motion.pressureX), float(motion.pressureY), float(motion.pinch), 0}};
    if (f.cover) {
        const auto sheet = PaperBounds::around(r.edge[1], r.edge[0] > .001f);
        size_t n = 0;
        for (const auto &b : *f.cover) {
            const double x = (b.left - f.anchor.x) / f.size, y = (b.top - f.anchor.y) / f.size;
            const double right = x + b.width / f.size, bottom = y + b.height / f.size;
            if (x > sheet.right || right < -sheet.left || y > sheet.bottom || bottom < -sheet.top)
                continue;
            auto &a = r.windows[n++];
            a[0] = float(x);
            a[1] = float(y);
            a[2] = float(right);
            a[3] = float(bottom);
            if (n == std::size(r.windows))
                break;
        }
        r.edge[3] = float(n);
    }
    return r;
}
bool drawWander(Ui &u, const Cat &pet, const SCPortrait &pose, const Wander::Frame &f, Spot p, const Box &clip) {
    const double size = f.size / u.k;
    const auto motion = f.underground() ? sc_roam_paper(f) : SCRoamPaper{};
    const bool leaving = f.move == Wander::Emerge;
    const double lift = motion.curl * (leaving ? 1. + .39 * ramp(.08, .36, f.sink) : 1.);
    const PaperEdge paper{{p.x + f.direction * size * .94, p.y + size * .38}, f.direction, size,
                          lift, motion.pinch, f.sink, f.move == Wander::Dive};
    u.clip(clip);
    if (f.air > .001 && f.air < .98 * f.size) {
        const double v = std::clamp(f.air / f.size, 0., 1.);
        const auto center = p + Spot{0, f.air / u.k};
        u.oval(center, size * (.38 - .15 * v), size * (.075 - .03 * v), with(dark, .18 * (1 - v)));
    }
    const RECT patch{LONG(std::floor(clip.x * u.k)), LONG(std::floor(clip.y * u.k)),
                     LONG(std::ceil(clip.right() * u.k)), LONG(std::ceil(clip.bottom() * u.k))};
    Studio::Paper params{};
    bool shaded = false;
    if (f.underground()) {
        params = paperLayers(f, motion, p, u.k);
        u.lift();
        // The hidden animal can turn independently of the physical fold.
        // Only the relief sees its heading. Keep the planner frame intact.
        SCRoamFrame stance = f;
        stance.direction = motion.heading;
        shaded = u.studio.paper(*u.page, params, patch, pet, stance);
        u.lower();
        if (!shaded) {
            // Without the pixel mask, never paint over another window.
            if (params.edge[3] > 0) {
                u.unclip();
                return true;
            }
            bulge(u, p, size, f.move == Wander::Under ? f.ripple : params.travel[1], motion);
            paper.paint(u, false);
        }
    }
    play(u, f, pet, pose, p, clip, false);
    bool ok = true;
    if (f.sink < .999) {
        const bool slipping = f.move == Wander::Dive || f.move == Wander::Emerge;
        // The card is behind the animal. Only the moving return of the
        // sheet hides the finished fur. Never translate the cursor or card.
        const auto at = p + Spot{motion.dx * size, motion.dy * size};
        std::shared_ptr<Studio::Canvas> plain;
        Box box{};
        u.lift();
        if (slipping)
            ok = u.studio.paperPet(pet, pose, *u.page, at.x * u.k, at.y * u.k, patch, params);
        if (!ok && !shaded && paper.entry && f.sink > .0005) {
            const Size pixels{int(std::ceil(2.7 * f.size)), int(std::ceil(2. * f.size))};
            plain = u.studio.canvas(pixels);
            if (plain && plain->page) {
                box = {paper.corner.x - (paper.side > 0 ? pixels.wide / u.k : 0.),
                       paper.corner.y - pixels.high / u.k, pixels.wide / u.k, pixels.high / u.k};
                u.studio.clear(*plain);
                ok = u.studio.draw(pet, pose, *plain, (at.x - box.x) * u.k, (at.y - box.y) * u.k);
            }
        } else if (!slipping || (!ok && !shaded)) {
            const auto bounds = leaving ? paper.crop(patch, u.k) : patch;
            ok = bounds.right <= bounds.left || bounds.bottom <= bounds.top ||
                 u.studio.draw(pet, pose, *u.page, at.x * u.k, at.y * u.k, true, true, &bounds);
        }
        u.lower();
        if (plain && ok)
            paper.crawl(u, *plain, box);
    }
    if (shaded && motion.curl > .001) {
        params.edge[2] = 1;
        u.lift();
        ok = u.studio.paper(*u.page, params, patch, pet, f) && ok;
        u.lower();
    } else if (!shaded && motion.curl > .001)
        paper.paint(u, true);
    if (f.play > 0) {
        const auto pos = play(u, f, pet, pose, p, clip, true);
        if (f.item != SCRoamBubbles) dust(u, pos, size, f.contact);
    } else if (f.contact > 0 && f.item != SCRoamBubbles)
        dust(u, p, size, f.contact * .72);
    u.unclip();
    return ok;
}
} // namespace win
