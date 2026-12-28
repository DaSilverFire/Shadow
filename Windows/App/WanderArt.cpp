#include "WanderArt.hpp"
#include "Toys.hpp"

namespace win {
namespace {
constexpr Tone dark{.095, .063, .153};
constexpr Tone day{1., .958, .774};
constexpr double circle = 6.283185307179586;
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
void bulge(Ui &u, Spot p, double size, const Wander::Frame &f) {
    const double amount = f.ripple;
    if (amount <= .002)
        return;
    const double step = std::sin(f.age * 16);
    p.y += size * (.023 * step - .21);
    const double width = size * (.43 + .018 * step), height = size * (.152 - .012 * step);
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
            crease.push_back({p.x - f.direction * width * (.76 + .63 * v),
                              p.y + i * height * (.7 + .21 * v - .71 * v * v)});
        }
        u.line(crease, with(i < 0 ? white : dark, amount * .14), std::max(.8, .012 * size));
    }
}

// The strip is attached to the physical side of the work area at both ends.
// The paper curls inwards in the middle and relaxes behind the tail.
struct PaperEdge {
    Spot at;
    double side, size, amount;
    Spot point(double v, double depth) const {
        const double q = 1. - v * v;
        const double lift = q * q * (1. - .19 * v);
        return {at.x - side * size * amount * lift * depth, at.y + size * (v * (.89 + .12 * amount) - .24)};
    }
    vector<Spot> contour(double depth) const {
        vector<Spot> line;
        line.reserve(35);
        for (int i = 0; i <= 34; ++i)
            line.push_back(point(i / 17. - 1, depth));
        return line;
    }
    void cast(Ui &u) const {
        if (amount <= .001)
            return;
        for (int i = 0; i < 9; ++i)
            u.shape(contour(1.07 - i * .074), with(dark, .054 * amount));
    }
    void turn(Ui &u) const {
        if (amount <= .001)
            return;
        const double opacity = std::clamp(amount * 3., 0., 1.);
        // The back of the lifted sheet rolls from warm grey to a narrow
        // bright crease. Leave a little shadow at the outside edge.
        constexpr Tone paper{.979, .97, .925}, underside{.59, .59, .65};
        u.shape(contour(.78), with(underside, opacity));
        for (int i = 0; i < 14; ++i) {
            const double k = i / 13.;
            u.shape(contour(.76 - .64 * k), with(mix(paper, underside, .13 + .80 * k * k), opacity * .52));
        }
        u.shape(contour(.135), with(dark, opacity * .24));
        u.line(contour(.77), with(white, opacity * .9), std::max(.8, size * .018 * amount));
        u.line(contour(.12), with(dark, .24 * opacity), std::max(.7, size * .012 * amount));
    }
};
} // namespace

SCOutput poseWander(SCCompanion *engine, const Wander::Frame &f, SCOptions opt, double t, SCPortrait &pose) {
    return sc_roam_pose(engine, f, opt, t, &pose);
}

static Studio::Paper relief(const Cat &cat, const Wander::Frame &f, Spot p, double scale) {
    const bool under = f.move == Wander::Under;
    // Facing the seam on entry, then moving away from it behind the paper.
    const float direction = float(f.move == Wander::Dive ? -f.direction : f.direction);
    const double amount = under && f.cover ? 1 : f.ripple;
    const double speed = std::clamp(f.pace / (6. * f.size), 0., 1.);
    Studio::Paper r{
        {float(p.x * scale), float(p.y * scale), float(f.size), float(std::fmod(f.age, 4096.))},
        {direction, float(amount), float(std::fmod(f.age * 14.25, circle)), float(speed)},
        {.193f, .093f, 0, 1},
        {float(f.fold), float(f.direction), 0, 0}};
    // Silhouettes stay recognizable even when there is no fur showing.
    switch (cat.family) {
    case SCSpeciesDog:
        r.features[0] = .105f;
        r.features[1] = .139f;
        r.features[2] = .07f;
        break;
    case SCSpeciesRabbit:
        r.features[0] = cat.longEars() ? .353f : .192f;
        r.features[1] = .10f;
        r.features[3] = .35f;
        break;
    case SCSpeciesFox:
        r.features[0] = cat.longEars() ? .31f : .225f;
        r.features[2] = .075f;
        r.features[3] = 1.36f;
        break;
    case SCSpeciesOtter:
        r.features[0] = .088f;
        r.features[1] = .089f;
        r.features[2] = .045f;
        r.features[3] = 1.08f;
        break;
    case SCSpeciesFerret:
        r.features[0] = .12f;
        r.features[1] = .10f;
        r.features[2] = .065f;
        r.features[3] = .92f;
        break;
    case SCSpeciesSquirrel:
        r.features[0] = 0.147f;
        r.features[1] = 0.086f;
        r.features[2] = 0.019f;
        r.features[3] = 1.49f;
        break;
    case SCSpeciesSkunk:
        r.features[0] = 0.089f;
        r.features[1] = 0.086f;
        r.features[2] = 0.061f;
        r.features[3] = 1.55f;
        break;
    case SCSpeciesHamster:
        r.features[0] = 0.118f;
        r.features[1] = 0.08f;
        r.features[2] = 0.026f;
        r.features[3] = 0.14f;
        break;
    case SCSpeciesGuineaPig:
        r.features[0] = 0.073f;
        r.features[1] = 0.104f;
        r.features[2] = 0.043f;
        r.features[3] = 0.0f;
        break;
    case SCSpeciesWolf:
        r.features[0] = 0.212f;
        r.features[1] = 0.107f;
        r.features[2] = 0.114f;
        r.features[3] = 1.23f;
        break;
    case SCSpeciesBear:
        r.features[0] = 0.138f;
        r.features[1] = 0.14f;
        r.features[2] = 0.069f;
        r.features[3] = 0.23f;
        break;
    case SCSpeciesRedPanda:
    case SCSpeciesRaccoon:
        r.features[0] = .155f;
        r.features[1] = .122f;
        r.features[3] = 1.37f;
        break;
    default:
        break;
    }
    if (f.cover) {
        size_t n = 0;
        for (const auto &b : *f.cover) {
            const double x = (b.left - f.anchor.x) / f.size, y = (b.top - f.anchor.y) / f.size;
            const double right = x + b.width / f.size, bottom = y + b.height / f.size;
            if (x > 1.21 || right < -1.21 || y > .91 || bottom < -1.41)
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
    const PaperEdge paper{{p.x + f.direction * size * .94, p.y}, f.direction, size, f.fold};
    u.clip(clip);
    if (f.air > .001 && f.air < .98 * f.size) {
        const double v = std::clamp(f.air / f.size, 0., 1.);
        const auto center = p + Spot{0, f.air / u.k};
        u.oval(center, size * (.38 - .15 * v), size * (.075 - .03 * v), with(dark, .18 * (1 - v)));
    }
    bool shaded = false;
    if (f.underground()) {
        auto params = relief(pet, f, p, u.k);
        const RECT patch{LONG(std::floor(clip.x * u.k)), LONG(std::floor(clip.y * u.k)),
                         LONG(std::ceil(clip.right() * u.k)), LONG(std::ceil(clip.bottom() * u.k))};
        u.lift();
        shaded = u.studio.paper(*u.page, params, patch);
        u.lower();
        if (!shaded) {
            bulge(u, p, size, f);
            paper.cast(u);
        }
    }
    play(u, f, pet, pose, p, clip, false);
    bool ok = true;
    if (f.sink < .999) {
        const bool slipping = f.move == Wander::Dive || f.move == Wander::Emerge;
        // Clip to the work area during the sideways step. Only the pet
        // moves under the fold. The open window and the real cursor stay put.
        const double x0 = slipping && paper.side < 0 ? std::max(clip.x, paper.at.x) : clip.x;
        const double x1 = slipping && paper.side > 0 ? std::min(clip.right(), paper.at.x) : clip.right();
        const RECT bounds{LONG(std::floor(x0 * u.k)), LONG(std::floor(clip.y * u.k)),
                          LONG(std::ceil(x1 * u.k)), LONG(std::ceil(clip.bottom() * u.k))};
        const double x = p.x + f.direction * f.sink * 1.88 * size;
        u.lift();
        ok = u.studio.draw(pet, pose, *u.page, x * u.k, p.y * u.k, true, true, &bounds);
        u.lower();
    }
    if (shaded && f.fold > .001) {
        auto params = relief(pet, f, p, u.k);
        params.edge[2] = 1;
        const RECT patch{LONG(std::floor(clip.x * u.k)), LONG(std::floor(clip.y * u.k)),
                         LONG(std::ceil(clip.right() * u.k)), LONG(std::ceil(clip.bottom() * u.k))};
        u.lift();
        u.studio.paper(*u.page, params, patch);
        u.lower();
    } else if (!shaded)
        paper.turn(u);
    if (f.play > 0) {
        const auto pos = play(u, f, pet, pose, p, clip, true);
        if (f.item != SCRoamBubbles) dust(u, pos, size, f.contact);
    } else if (f.contact > 0 && f.item != SCRoamBubbles)
        dust(u, p, size, f.contact * .72);
    u.unclip();
    return ok;
}
} // namespace win
