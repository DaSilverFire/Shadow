#include "LivingArt.hpp"

namespace win {
const wchar_t *LivingArt::title(int kind) {
    static const wchar_t *labels[]{L"Furniture", L"Bed",     L"Scratching post", L"Food bowl",
                                   L"Tunnel",    L"Toy box", L"Cardboard box"};
    return labels[kind >= 1 && kind <= 6 ? kind : 0];
}
const wchar_t *LivingArt::action(int event) {
    static const wchar_t *events[]{L"Exploring",
                                   L"Petting",
                                   L"Pick up",
                                   L"Gentle toss",
                                   L"Jump",
                                   L"Land",
                                   L"Chase",
                                   L"Wrestle",
                                   L"Cuddle",
                                   L"Groom",
                                   L"Steal a toy",
                                   L"Sleep together",
                                   L"Knock it off",
                                   L"Tail spin",
                                   L"Surprise",
                                   L"Race to pointer",
                                   L"Pretend pointer",
                                   L"Zoomies",
                                   L"Box nap",
                                   L"Rest in bed",
                                   L"Scratch",
                                   L"Snack",
                                   L"Hide in tunnel",
                                   L"Play with toys",
                                   L"Tag",
                                   L"High five",
                                   L"Leapfrog",
                                   L"Ledge peek",
                                   L"Tightrope",
                                   L"Pounce",
                                   L"Orbit",
                                   L"Climb up",
                                   L"Slide down",
                                   L"Dance duet",
                                   L"Nose boop"};
    static_assert(std::size(events) == SCLiveEventCount);
    return events[event > 0 && event < SCLiveEventCount ? event : 0];
}
bool LivingArt::load(Ui &ui, int kind) {
    if (kind < 1 || kind > 6)
        return false;
    auto &pair = art[kind - 1];
    if (!std::exchange(tried[kind - 1], true)) {
        for (int i = 0; i < 2; ++i) {
            const auto name = L"LIVING_" + std::to_wstring(kind) + (i ? L"_FRONT" : L"_BACK");
            int w = 0, h = 0;
            const auto data = decode(Resource::find(name.c_str(), L"PNG"), w, h);
            if (w != 512 || h != 512 || data.size() != size_t(w * h * 4))
                return false;
            pair[i] = ui.art(data.data(), w, h, 4 * w, 1, .5, .75);
            if (pair[i])
                ++uploads;
        }
    }
    return pair[0] && pair[1];
}
bool LivingArt::ready(Ui &ui) {
    for (int k = 1; k <= 6; ++k)
        if (!load(ui, k))
            return false;
    return true;
}
void LivingArt::item(Ui &u, int kind, Spot feet, double size, Layer layer, double angle,
                     double opacity) {
    if (!(size > 0 && opacity > 0) || !load(u, kind))
        return;
    const auto &pair = art[kind - 1];
    const double scale = 1.2 * size / 512.;
    if (layer != Front) {
        const double w = size * (kind == SCLiveFoodItem ? .29 : kind == SCLivePostItem ? .32 : .46);
        const auto center = feet + Spot{0, .066 * size};
        for (int i = 4; i > 0; --i)
            u.oval(center, w * (.79 + .08 * i), size * (.035 + .016 * i),
                   {.07f, .04f, .105f, float(opacity * .049)});
        u.place(pair[0], feet, scale, 1, angle, opacity);
    }
    if (layer != Back)
        u.place(pair[1], feet, scale, 1, angle, opacity);
}
LivingArt::Accent LivingArt::reaction(const LivingScene &scene, int index) {
    const auto &a = scene.actors.at(index);
    if (!scene.visible(index) || !a.event)
        return {};
    const auto &f = scene.pose(index);
    const double t = std::clamp(a.eventPhase, 0., 1.), s = a.size;
    const double alpha = f.opacity * std::min({1., 7. * t, 8. * (1. - t)});
    const auto paws = [&](int n) {
        const auto &actor = scene.actors[n];
        return SCPoint{actor.anchor.x + std::sin(actor.yaw) * actor.size * .28,
                       actor.anchor.y - .16 * actor.size};
    };
    switch (a.event) {
    case SCLiveCuddle:
    case SCLivePet:
    case SCLiveGroom:
        return {Accent::Heart,
                {a.anchor.x + .14 * s * std::sin(7 * t), a.anchor.y - (.95 + .38 * t) * s},
                .26 * s,
                t,
                alpha};
    case SCLiveDizzy:
    case SCLiveStartle:
        return {Accent::Stars, {a.anchor.x, a.anchor.y - s * 1.03}, .54 * s, t, alpha};
    case SCLiveMimic:
        return {Accent::Pointer, paws(index), .14 * s, t, alpha};
    case SCLiveSteal:
        if (a.lead && a.partner >= 0 && a.partner < SCLivePetLimit && scene.visible(a.partner)) {
            const auto p = paws(a.partner), q = paws(index);
            const double u = std::clamp((t - .44) / .20, 0., 1.);
            return {Accent::Ball,
                    {p.x + (q.x - p.x) * u, p.y + (q.y - p.y) * u - .19 * s * 4 * u * (1 - u)},
                    .25 * s,
                    t,
                    alpha};
        }
        break;
    case SCLiveToy:
        for (const auto &prop : scene.props)
            if (prop.visible && prop.key == a.prop) {
                const auto q = paws(index);
                const double u = std::clamp((t - .14) / .52, 0., 1.);
                return {
                    Accent::Ball,
                    {prop.anchor.x + (q.x - prop.anchor.x) * u,
                     (prop.anchor.y - prop.size * .16) * (1 - u) + q.y * u - .86 * s * 4 * u * (1 - u)},
                    .24 * s,
                    t,
                    alpha};
            }
        break;
    }
    return {};
}
void LivingArt::paint(Ui &u, const Accent &a, Spot at, double d) {
    if (a.kind == Accent::None || a.opacity <= 0 || d < .5)
        return;
    const auto old = u.fade;
    u.fade *= a.opacity;
    const Colour ink{.20f, .12f, .19f, 1.f}, cream{1.f, .98f, .88f, 1.f};
    if (a.kind == Accent::Heart) {
        u.icon(Icon::Heart, at, d, cream);
        u.icon(Icon::Heart, at, d * .82, {.99f, .24f, .38f, 1});
    } else if (a.kind == Accent::Stars) {
        for (int n = 0; n < 3; ++n) {
            const double angle = 10. * a.phase + n * 2.0944;
            const auto p = at + Spot{.39 * d * std::sin(angle), .19 * d * std::cos(angle)};
            u.icon(Icon::Sparkle, p, d * .35, ink);
            u.icon(Icon::Sparkle, p, d * .29, {1.f, .8f, .25f, 1});
        }
    } else if (a.kind == Accent::Ball) {
        u.disc(at, d * .51, ink);
        u.disc(at, d * .44, {.10f, .60f, .65f, 1});
        u.oval(at, d * .416, d * .12, {1.f, .78f, .24f, 1});
        u.disc(at + Spot{-.18 * d, -.19 * d}, .09 * d, cream);
    } else {
        u.disc(at, d * .52, cream);
        u.disc(at, d * .40, ink);
        u.disc(at, d * .21, {1.f, .80f, .28f, 1});
    }
    u.fade = old;
}
void LivingArt::room(Ui &u, const LivingScene &scene, const Box &clip) {
    // The UI measures points, the poses and projection have already been
    // sampled in backing pixels. Never apply the display scale twice.
    const double k = u.k;
    const auto paintItem = [&](const SCLivingProp &f, Layer layer) {
        item(u, f.kind, {f.anchor.x / k, f.anchor.y / k}, f.size / k, layer, f.angle, f.opacity);
    };
    u.clip(clip);
    for (const auto &f : scene.props)
        if (f.visible)
            paintItem(f, f.actor >= 0 ? Back : Whole);
    const RECT crop{LONG(std::ceil(clip.x * k)), LONG(std::ceil(clip.y * k)),
                    LONG(std::floor(clip.right() * k)), LONG(std::floor(clip.bottom() * k))};
    std::array<int, SCLivePetLimit> order{0, 1, 2};
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return scene.actors[a].ground.y < scene.actors[b].ground.y; });
    for (int i : order) {
        if (!scene.visible(i))
            continue;
        const auto &model = *scene.cat(i);
        const auto &pose = scene.drawing(i);
        const auto &out = scene.pose(i);
        const auto feet = out.anchor;
        RECT visible = crop;
        if (const auto bottom = scene.lowerEdge(i))
            visible.bottom = std::min(visible.bottom, LONG(std::floor(*bottom)));
        if (visible.bottom <= visible.top)
            continue;
        if (out.opacity > .998) {
            u.lift();
            u.studio.draw(model, pose, *u.page, feet.x, feet.y, true, true, &visible);
            u.lower();
        } else {
            auto &image = fade[i];
            const int side = std::clamp(int(std::ceil(pose.span * 8.5)), 32, 2048);
            if (!image || image->size.wide < side)
                image = u.studio.canvas({side, side});
            if (!image)
                continue;
            const double x = std::floor(feet.x - side * .5), y = std::floor(feet.y - side * .68);
            u.lift();
            u.studio.clear(*image);
            const bool ok = u.studio.draw(model, pose, *image, feet.x - x, feet.y - y, true);
            u.lower();
            if (ok) {
                u.clip({clip.x, clip.y, clip.w, visible.bottom / k - clip.y});
                u.picture(image->page.get(), {x / k, y / k, image->size.wide / k, image->size.high / k},
                          out.opacity);
                u.unclip();
            }
        }
    }
    for (const auto &f : scene.props)
        if (f.visible && f.actor >= 0)
            paintItem(f, Front);
    if (!u.reduced)
        for (int i : order) {
            const auto a = reaction(scene, i);
            paint(u, a, {a.position.x / k, a.position.y / k}, a.diameter / k);
        }
    u.unclip();
}
} // namespace win
