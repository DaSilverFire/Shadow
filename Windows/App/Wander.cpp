#include "Wander.hpp"

namespace win {
void Wander::start(SCDisplay work, double size, SCPoint from, double yaw, const SCModel *motion,
                   const RoamSettings &settings, bool tricks) {
    stop();
    if (!enough(work, size))
        return;
    sc_roam_start(route.get(), work, size, from, yaw);
    if (fits(work, size)) {
        family = motion ? int(sc_model_species(motion)) : -1;
        sc_roam_memes(route.get(), settings.allowsMemes(tricks) ? family : -1);
        // The starting point may be on the game display. Use the planner's
        // bounded position for frame zero as well as all subsequent frames.
        static_cast<SCRoamFrame &>(result) = sc_roam_advance(route.get(), 0., 1., from, {});
    }
}
void Wander::stop() {
    sc_roam_stop(route.get());
    family = -1;
    requested = SCRoamNone;
    result = {};
    cover.reset();
}
void Wander::observe(const vector<Surface> &view, double now) {
    if (!active())
        return;
    const auto count = std::min<size_t>(64, view.size());
    sc_roam_observe(route.get(), view.data(), int32_t(count), now);
    auto boxes = std::make_shared<vector<SCDisplay>>();
    boxes->reserve(count);
    for (size_t j = 0; j < count; ++j) {
        const auto &b = view[j].box;
        if (b.width > 0 && b.height > 0 && std::isfinite(b.left + b.top + b.width + b.height))
            boxes->push_back(b);
    }
    cover = std::move(boxes);
}
void Wander::tryMove(Move move, Item toy) {
    if (!active())
        return;
    requested = move == Toss ? SCRoamBall : toy;
    sc_roam_try(route.get(), move);
}
bool Wander::tryMeme(int kind) {
    if (!active() || !sc_roam_try_meme(route.get(), kind))
        return false;
    requested = SCRoamNone;
    return true;
}
Wander::Frame Wander::advance(double dt, double tempo, SCPoint attention, const RoamSettings &s,
                              bool tricks, std::optional<SCPoint> visitor) {
    if (!active())
        return {};
    sc_roam_memes(route.get(), s.allowsMemes(tricks) ? family : -1);
    auto &bag = bags[pet];
    const Item next = requested == SCRoamNone ? bag.peek(rng) : requested;
    const SCRoamOptions options{
        s.windows, s.play, s.wallpaper, tricks, next, visitor.has_value(), visitor.value_or(SCPoint{})};
    const auto step = sc_roam_advance(route.get(), dt, tempo, attention, options);
    if (step.item && (result.item != step.item || result.elapsed > step.elapsed)) {
        if (requested == SCRoamNone)
            bag.draw(rng);
        requested = SCRoamNone;
    }
    static_cast<SCRoamFrame &>(result) = step;
    result.cover = result.underground() ? cover : nullptr;
    return result;
}
} // namespace win
