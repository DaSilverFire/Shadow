#include "LivingLayers.hpp"
namespace win {
namespace {
RECT viewport(SCDisplay box) {
    return {LONG(std::ceil(box.left)), LONG(std::ceil(box.top)), LONG(std::floor(box.left + box.width)),
            LONG(std::floor(box.top + box.height))};
}
} // namespace
LivingLayers::LivingLayers(Studio &s) : studio(s), paint(s) {
    previous.reserve(30);
    ordered.reserve(30);
}
void LivingLayers::hide() {
    for (auto &stage : pets)
        if (stage)
            stage->hide();
    for (auto &tile : below)
        tile.hide();
    for (auto &tile : above)
        tile.hide();
    for (auto &tile : accents)
        tile.hide();
    previous.clear();
}
bool LivingLayers::furniture(Tile &tile, const SCLivingProp &f, LivingArt::Layer layer,
                             SCDisplay display) {
    const double size = f.size;
    if (!tile.glass)
        tile.glass = std::make_unique<Glass>(studio, L"ShadowLivingObject094");
    auto &g = *tile.glass;
    const int side = std::clamp(int(std::ceil(2.24 * size)) + 4, 24, 2048);
    const POINT origin{LONG(std::lround(f.anchor.x - side * .5)),
                       LONG(std::lround(f.anchor.y - side * .5))};
    const RECT view = viewport(display);
    const bool redraw = f.kind != tile.kind || size != tile.size || tile.angle != f.angle ||
                        tile.layer != layer || !g.bits || !g.used.wide;
    if (redraw) {
        if (!g.prepare({side, side}))
            return false;
        studio.clear(*g.canvas);
        paint.begin(*g.canvas, 1, now(), {});
        art.item(paint, f.kind, {side * .5, side * .5}, size, layer, f.angle);
        if (!paint.end() || !g.fetch({side, side}, origin))
            return false;
        ++drawn;
        tile.kind = f.kind;
        tile.size = size;
        tile.angle = f.angle;
        tile.layer = layer;
    }
    if (redraw || !g.shown || g.at.x != origin.x || g.at.y != origin.y || tile.opacity != f.opacity ||
        !EqualRect(&tile.viewport, &view)) {
        g.at = origin;
        tile.opacity = f.opacity;
        tile.viewport = view;
        if (!g.part(g, view, 0, f.opacity))
            return false;
    }
    if (g.shown)
        ordered.push_back(g.window);
    return true;
}
bool LivingLayers::effect(Tile &tile, const LivingArt::Accent &effect, SCDisplay display) {
    if (!tile.glass)
        tile.glass = std::make_unique<Glass>(studio, L"ShadowLivingSign094");
    auto &g = *tile.glass;
    const int side = std::clamp(int(std::ceil(effect.diameter * 1.6)) + 6, 16, 1024);
    const POINT origin{LONG(std::lround(effect.position.x - side * .5)),
                       LONG(std::lround(effect.position.y - side * .5))};
    if (!g.prepare({side, side}))
        return false;
    studio.clear(*g.canvas);
    paint.begin(*g.canvas, 1, now(), {});
    LivingArt::paint(paint, effect, {side * .5, side * .5}, effect.diameter);
    if (!paint.end() || !g.fetch({side, side}, origin) || !g.part(g, viewport(display), 0, 1))
        return false;
    if (g.shown)
        ordered.push_back(g.window);
    return true;
}
void LivingLayers::sortWindows() {
    if (ordered == previous)
        return;
    if (!Stage::offstage) {
        // Only our own click-through windows move, and only if their order changed.
        HDWP batch = BeginDeferWindowPos(int(ordered.size()));
        for (const auto window : ordered)
            if (batch)
                batch = DeferWindowPos(batch, window, HWND_TOPMOST, 0, 0, 0, 0,
                                       SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER |
                                           SWP_NOSENDCHANGING);
        if (!batch || !EndDeferWindowPos(batch))
            return;
    }
    previous = ordered;
}
bool LivingLayers::show(const LivingScene &state, const LivingFrame &in, const vector<Display> &displays,
                        const std::set<int> &blocked, const DotStyle *effects, bool click, Stage *lead) {
    if (!in.screens.count || in.paused) {
        hide();
        return true;
    }
    ordered.clear();
    const auto safeScreen = [&](SCPoint p) {
        const int i = in.screens.displayAt(p);
        return i < 0 || blocked.contains(in.screens.indices[i]) ? -1 : i;
    };
    const auto stacks = [&](bool front) {
        for (int i = 0; i < SCLivePropLimit; ++i) {
            auto &tile = (front ? above : below)[i];
            const auto &prop = state.props[i];
            const int screen = prop.visible ? safeScreen(prop.anchor) : -1;
            if (screen < 0 || prop.opacity <= .001 || (front && prop.actor < 0)) {
                tile.hide();
                if (!prop.visible)
                    tile = {};
                continue;
            }
            const auto which = front            ? LivingArt::Front
                               : prop.actor < 0 ? LivingArt::Whole
                                                : LivingArt::Back;
            if (!furniture(tile, prop, which, in.screens.safe[screen]))
                return false;
        }
        return true;
    };
    if (!stacks(false)) {
        hide();
        return false;
    }
    bool healthy = true;
    std::array<int, SCLivePetLimit> order{0, 1, 2};
    std::sort(order.begin(), order.end(),
              [&](int a, int b) { return state.actors[a].ground.y < state.actors[b].ground.y; });
    for (int i : order) {
        // The real controller keeps sole ownership of the lead's stage
        // including the cursor, effects, rings and device recovery.
        auto *p = !i && lead ? lead : pets[i].get();
        const int index = state.visible(i) ? safeScreen(state.pose(i).anchor) : -1;
        if (index < 0) {
            if (p && p != lead)
                p->hide();
            if (!state.cat(i))
                pets[i].reset();
            continue;
        }
        if (!p) {
            pets[i] = std::make_unique<Stage>(studio);
            p = pets[i].get();
        }
        p->protect(displays, blocked);
        SCDisplay bounds = in.screens.safe[index];
        if (p == lead && !state.actors[0].driven)
            bounds = displays.at(in.screens.indices[index]).limits;
        const auto bottom = state.lowerEdge(i);
        if (bottom)
            bounds.height = std::min(bounds.height, std::floor(*bottom) - bounds.top);
        if (!p->show(*state.cat(i), state.drawing(i), state.pose(i), in.scale[index], bounds, false,
                     bottom.has_value()))
            healthy = false;
        if (p->visible())
            ordered.push_back(p->handle());
    }
    if (!stacks(true)) {
        hide();
        return false;
    }
    for (int i : order) {
        auto &tile = accents[i];
        const auto fx = LivingArt::reaction(state, i);
        const int index = fx.kind != LivingArt::Accent::None ? safeScreen(fx.position) : -1;
        if (in.reduced || index < 0 || fx.opacity <= 0)
            tile.hide();
        else if (!effect(tile, fx, in.screens.safe[index])) {
            tile.hide();
            healthy = false;
        }
    }
    sortWindows();
    if (pets[0]) {
        const int idx = safeScreen(in.pointer);
        if (effects && !in.reduced && in.pointerActive && idx >= 0 && pets[0]->visible()) {
            DotStyle style = *effects;
            style.decor.motion = TipMotion::Still;
            pets[0]->decorate({LONG(std::lround(in.pointer.x)), LONG(std::lround(in.pointer.y))},
                              UINT(std::lround(96 * in.scale[idx])), style, click, in.now);
        } else
            pets[0]->clearDecor();
    }
    return healthy;
}
} // namespace win
