#include "LivingScene.hpp"
#include "PetFiles.hpp"

namespace win {
int LivingFrame::screen(int index) const {
    for (int i = 0; i < screens.count; ++i)
        if (screens.indices[i] == index)
            return i;
    return -1;
}
void LivingFrame::add(SCDisplay bounds, int index, double dpi, bool blocked) {
    const int n = screens.count;
    screens.add(bounds, index, blocked);
    if (screens.count != n)
        scale[n] = std::clamp(dpi, .5, 4.);
}

LivingScene::LivingScene(uint64_t seed) {
    for (int i = 0; i < SCLivePetLimit; ++i) {
        cast[i].engine = sc_create(seed + 117 * i + 31);
        if (!cast[i].engine)
            throw std::bad_alloc();
    }
    world = sc_living_new(seed);
    follow = sc_create(seed + 1);
    if (!world || !follow) {
        sc_destroy(follow);
        sc_living_free(world);
        throw std::bad_alloc();
    }
    sc_cursor_mode(follow, 0); // never substitute for the OS pointer
}
LivingScene::~LivingScene() {
    sc_living_free(world);
    sc_destroy(follow);
}
void LivingScene::reset() {
    sc_living_reset(world);
    sc_reset(follow);
    for (auto &player : cast) {
        sc_reset(player.engine);
        player.output = {};
        player.portrait = {};
    }
    actors = {};
    pets = {};
    props = {};
    primary = {};
    primaryPose = {};
    tracking = false;
    placed = {};
    items = {};
    demonstration.reset();
}
void LivingScene::request(int event, int actor, int partner, uintptr_t prop) {
    if (event > SCLiveNone && event < SCLiveEventCount && actor >= 0 && actor < SCLivePetLimit &&
        partner >= -1 && partner < SCLivePetLimit)
        demonstration = Request{event, actor, partner, prop};
}
void LivingScene::cue(int clip) {
    if (clip >= 0 && clip < SCClipCount)
        sc_request(follow, clip);
}
void LivingScene::bind(const Prefs &p, int index, double t, const CatRef &main) {
    auto &player = cast[index];
    const wstring id = index ? p.living.occupant(index - 1, t) : p.cat;
    CatRef next;
    if (!id.empty() && (index == 0 || (id != p.cat && (index != 2 || id != cast[1].id)))) {
        const auto *visitor = index ? &p.living.visitors[index - 1] : nullptr;
        if (visitor && visitor->active(t) && visitor->pet)
            next = visitor->pet;
        else if (!index && main)
            next = main;
        else if (const auto *file = p.file(id); file && file->name == p.base(id)) {
            CatRef model = player.id == id && file->matches(player.pet) ? player.pet
                           : synchronous                                ? file->open()
                                                                        : file->fetch();
            if (model) {
                const auto &profile = p.profile(id);
                next = forProfile(model, profile, id, p.modelDirectory);
                if (profile.fit && next && !next->imported)
                    next.reset();
            } else if (file->opens() && file->available())
                pending = true;
        }
    }
    if (player.pet == next && id == player.id)
        return;
    const bool replaced =
        !player.pet || !next || player.id != id || player.pet->motion() != next->motion();
    if (replaced) {
        // Model handles are borrowed. Detach before dropping the previous CatRef.
        sc_reset(player.engine);
        sc_use_model(player.engine, next ? next->motion() : nullptr);
        if (!index) {
            sc_reset(follow);
            sc_use_model(follow, next ? next->motion() : nullptr);
            sc_cursor_mode(follow, 0);
            tracking = false;
        }
        player.key = next ? uintptr_t(Cat::another()) : 0;
    }
    player.pet = std::move(next);
    player.id = id;
}
void LivingScene::furnish(const LivingSetup &setup, const LivingFrame &in) {
    for (int j = 0; j < SCLivePropLimit; ++j) {
        auto &piece = items[j];
        if (size_t(j) >= setup.furniture.size()) {
            piece = {};
            placed[j] = {};
            continue;
        }
        const auto &entry = setup.furniture[j];
        const int slot = in.screen(entry.display);
        if (slot < 0 || !entry.valid()) {
            piece = {};
            placed[j] = {};
            continue;
        }
        const auto &s = in.screens.safe[slot];
        const double width =
            std::min({in.size * in.scale[slot] * entry.size * .01, s.width * .6, s.height * .6});
        const SCPoint position{s.left + s.width * entry.u, s.top + s.height * entry.v};
        const bool same = piece.key && entry == placed[j] && piece.size == width &&
                          piece.anchor.x == position.x && piece.anchor.y == position.y;
        const bool pin = entry.perch && setup.windows;
        if (same && !pin && !piece.ledge)
            continue;
        // Keep a moving support stable. Retry a waiting pin, but let a fall
        // finish before offering a different window. A knocked item should
        // stay off the ledge it just left.
        if (same && pin && piece.ledge) {
            const auto &prior = props[j];
            if ((prior.key == piece.key && (prior.falling || prior.ledge == piece.ledge)) ||
                std::any_of(in.windows.begin(), in.windows.end(),
                            [&](const auto &w) { return w.key == piece.ledge && w.perch; }))
                continue;
        }
        uintptr_t support = 0;
        if (pin) {
            double closest = s.height;
            for (const auto &w : in.windows) {
                const auto &r = w.box;
                const double delta = std::abs(r.top - position.y);
                if (w.key && w.perch && r.top >= s.top + 1.17 * width &&
                    r.top <= s.top + s.height - .23 * width && r.left + width * .55 <= position.x &&
                    position.x <= r.left + r.width - width * .55 && delta < closest &&
                    in.screens.displayAt({position.x, r.top}) == slot) {
                    support = w.key;
                    closest = delta;
                }
            }
            // Keeping the old input leaves a settled decoration on the floor.
            if (same && !support)
                continue;
        }
        piece = {entry.key, support, position, width, entry.kind, entry.tint};
        placed[j] = entry;
    }
}
bool LivingScene::moving() const {
    if (pending)
        return true;
    for (const auto &a : actors)
        if (a.visible && (a.move == SCLiveRun || a.move == SCLiveWalk || a.move == SCLiveAir ||
                          a.move == SCLiveHeld ||
                          (a.event && a.event != SCLiveBed && a.event != SCLiveBoxNap &&
                           a.event != SCLiveSleepTogether)))
            return true;
    for (const auto &item : props)
        if (item.falling)
            return true;
    return tracking && (primary.velocity > .1 ||
                        (primary.clip != SCSleep && primary.clip != SCIdle && primary.clip != SCSit));
}
int LivingScene::count() const {
    int n = 0;
    for (int i = 0; i < SCLivePetLimit; ++i)
        if (visible(i))
            ++n;
    return n;
}
double LivingScene::step(const Prefs &p, const LivingFrame &in, const CatRef &main,
                         const Follower *desktop) {
    const auto habits=[&] {
        const int hour=in.hour ? *in.hour : LivingHabit::localHour();
        for (int i=0;i<SCLivePetLimit;++i) {
            const auto preference=p.living.habit(cast[i].id);
            // The favorite follows an item key, not an array slot. A
            // temporarily absent monitor cannot lend its spot elsewhere.
            const auto favorite=std::any_of(items.begin(),items.end(),[&](const auto &item){
                return item.key && item.key==preference.favorite;
            }) ? preference.favorite : 0;
            sc_living_habit(world,i,pets[i].key,favorite,preference.mode(hour),hour);
        }
    };
    if (in.paused || !in.screens.count || !std::isfinite(in.now)) {
        if (!halted) {
            SCLivingInput silence{};
            silence.paused = 1;
            silence.now = std::isfinite(in.now) ? in.now : 0;
            habits();
            sc_living_step(world, &silence, actors.data(), props.data());
            sc_reset(follow);
            tracking = false;
            actors = {};
            props = {};
        }
        halted = true;
        return .12;
    }
    halted = pending = false;
    const int pointer = in.pointerActive ? in.screens.displayAt(in.pointer) : -1;
    const int home = pointer >= 0 ? pointer : std::max(0, in.screen(in.defaultDisplay));
    furnish(p.living, in);
    for (int i = 0; i < SCLivePetLimit; ++i) {
        const auto oldKey = pets[i].key;
        const auto oldStart = pets[i].anchor;
        bind(p, i, in.now, main);
        pets[i] = {};
        if (!cat(i))
            continue;
        const int index = i && in.screens.count > 1 ? (home + i) % in.screens.count : home;
        const auto &bounds = in.screens.safe[index];
        const double size =
            std::min({in.size * in.scale[index], bounds.height * .46, bounds.width * .42});
        pets[i] = {cast[i].key,
                   {bounds.left + bounds.width * (i == 1   ? .25
                                                  : i == 2 ? .74
                                                           : .50),
                    bounds.top + bounds.height - .34 * size},
                   size,
                   cat(i)->movement(),
                   p.living.personality(cast[i].id)};
        if (!i)
            continue;
        if (oldKey == pets[i].key && in.screens.displayAt(oldStart) >= 0) {
            pets[i].anchor = oldStart;
            continue;
        }
        // Try nearby clear spots before resorting to the least crowded
        // one. This runs on entry, never nudges a walking pet or a toy.
        double best = -1.e9;
        SCPoint start = pets[i].anchor;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 11; ++col) {
                const SCPoint candidate{bounds.left + .72 * size +
                                            col * (bounds.width - 1.44 * size) / 10.,
                                        bounds.top + bounds.height - (.33 + .76 * row) * size};
                if (candidate.y < bounds.top + 1.18 * size)
                    continue;
                double clearance = 1.08;
                const auto avoid = [&](SCPoint other, double span) {
                    const auto distance =
                        std::hypot(candidate.x - other.x, (candidate.y - other.y) * 1.15);
                    clearance = std::min(clearance, 2 * distance / (size + span));
                };
                for (const auto &item : items)
                    if (item.key)
                        avoid(item.anchor, item.size);
                for (int m = 0; m < i; ++m)
                    if (pets[m].key)
                        avoid(actors[m].visible ? actors[m].anchor
                                                : (!m && pointer >= 0 ? in.pointer : pets[m].anchor),
                              pets[m].size);
                const double score =
                    clearance - .03 * row - .02 * std::abs(candidate.x - pets[i].anchor.x) / size;
                if (score > best) {
                    start = candidate;
                    best = score;
                }
            }
        pets[i].anchor = start;
    }
    auto options = p.options();
    if (desktop && cat(0) && pointer >= 0) {
        primary = desktop->output;
        primaryPose = desktop->portrait;
        nextPrimary = primary.nextTick;
        tracking = true;
    } else if (cat(0) && pointer >= 0) {
        SCInput normal{};
        normal.now = in.now;
        normal.pointer = in.practiceTarget.value_or(in.pointer);
        normal.screen = in.screens.safe[pointer];
        if (in.dragging && !in.reduced && !in.touch.held && !in.practiceTarget)
            normal.hold = SCHoldDrag;
        normal.scale = pets[0].size / 108.;
        options.size = 108.;
        if (!tracking) {
            sc_reset(follow);
            sc_cursor_mode(follow, 0);
        }
        tracking = true;
        sc_tell(follow, {p.tricks && !in.reduced, 0, 0, 0});
        sc_nap_after(follow, p.motion().sleep);
        primary = sc_step(follow, options, normal);
        sc_portrait(follow, &primaryPose);
        nextPrimary = primary.nextTick;
    } else
        tracking = false;
    SCLivingInput next{};
    next.now = in.now;
    next.pointer = tracking ? in.pointer
                            : SCPoint{in.screens.safe[home].left + .5 * in.screens.safe[home].width,
                                      in.screens.safe[home].top + .6 * in.screens.safe[home].height};
    next.flags = p.living.flags(in.reduced, tracking && in.touch.button);
    if (!tracking || !in.allowPointerPlay || in.reduced || in.dragging ||
        in.touch.held || in.touch.pressed)
        next.flags &= ~SCLivePointerPlay;
    if (tracking) {
        next.primary = &primary;
        next.primaryYaw = primaryPose.yaw;
        next.pressed = in.touch.pressed;
        next.held = in.touch.held;
        next.button = in.touch.button;
    }
    next.screens = in.screens.safe.data();
    next.screenCount = in.screens.count;
    next.windows = in.windows.data();
    next.windowCount = int(std::min<size_t>(SCLiveWindowLimit, in.windows.size()));
    next.pets = pets.data();
    next.petCount = SCLivePetLimit;
    next.items = items.data();
    next.itemCount = SCLivePropLimit;
    if (demonstration && !pending) {
        const auto &d = *demonstration;
        sc_living_force(world, d.event, d.actor, d.partner, d.prop);
        demonstration.reset();
    }
    habits();
    double delay = sc_living_step(world, &next, actors.data(), props.data());
    for (int i = 0; i < SCLivePetLimit; ++i) {
        auto &a = actors[i];
        auto &player = cast[i];
        player.boxEdge.reset();
        if (!a.visible || !player.pet)
            continue;
        if (!i && tracking && !a.driven) {
            player.output = primary;
            player.portrait = primaryPose;
            delay = std::min(delay, primary.nextTick);
        } else {
            player.output = sc_living_act(player.engine, options, &a, in.now);
            sc_portrait(player.engine, &player.portrait);
            if (a.event == SCLiveLedgePeek && a.ledge) {
                const double dip = ramp(.465, .61, a.eventPhase) * (1. - ramp(.827, .982, a.eventPhase));
                if (dip > 0.) {
                    // Only the drawing dips behind the rail. Keep support,
                    // pointer contact and the unshifted ledge in world space.
                    player.boxEdge = a.anchor.y;
                    player.output.anchor.y += .30 * a.size * dip;
                    player.portrait.anchor.y += .30 * a.size * dip;
                    player.portrait.poolCount = 0;
                }
            } else if (a.event == SCLiveBoxNap || a.event == SCLiveBed) {
                // Raise the drawing into the cushion, then mask the feet
                // behind the front wall. Leave pointer and physics intact.
                const bool bed = a.event == SCLiveBed;
                for (const auto &box : props) {
                    if (!box.visible || box.actor != i || box.kind != (bed ? SCLiveBedItem : SCLiveBoxItem))
                        continue;
                    const auto ease = [](double t) {
                        t = std::clamp(t, 0., 1.);
                        return t * t * (3. - 2. * t);
                    };
                    const double inside = ease(a.eventPhase / .25) * ease((1. - a.eventPhase) / .19);
                    const double dy = -std::min(.29 * a.size, (bed ? .045 : .255) * box.size) * inside;
                    player.output.anchor.y += dy;
                    player.portrait.anchor.y += dy;
                    player.boxEdge = box.anchor.y - box.size * (bed ? .012 : .035);
                    if (inside > .8)
                        player.portrait.poolCount = 0;
                    break;
                }
            }
        }
    }
    return pending ? .016 : delay;
}
} // namespace win
