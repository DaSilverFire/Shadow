#include "EdgePlay.hpp"

namespace win {
namespace {
bool same(SCDisplay a, SCDisplay b) {
    return a.left == b.left && a.top == b.top && a.width == b.width && a.height == b.height;
}
bool intersects(SCDisplay a, SCDisplay b) {
    return a.left < b.left + b.width && b.left < a.left + a.width && a.top < b.top + b.height && b.top < a.top + a.height;
}
} // namespace

std::optional<ZoomPlan> ZoomSettings::draw(std::mt19937 &rng, Landing prior, bool crosshair, bool otherDisplay) const {
    constexpr double chance[] = {0, .06, .21, .51};
    const auto pick = [&] { return std::generate_canonical<double, 53>(rng); };
    if (crosshair || (otherDisplay && !spare) || frequency == Off || pick() >= chance[frequency])
        return {};
    Landing chosen = end;
    if (chosen == Landing::Mix)
        do {
            chosen = Landing(std::uniform_int_distribution<int>(1, 3)(rng));
        } while (chosen == prior);
    const double lengthRoll = pick();
    const double seconds = length == Short || (length == Varied && lengthRoll < .64) ? mix(5.4, 10, pick())
                         : length == Long ? mix(30, 60, pick()) : lengthRoll < .90 ? mix(10, 27, pick()) : mix(27, 60, pick());
    return ZoomPlan{seconds, chosen};
}

// Integrate the stride, not screen coordinates. Both fragments of a wrap use one pose.
VerticalRun::VerticalRun(ZoomPlan p, SCDisplay d, double lane, double span, double tempo)
    : plan(p), screen(d), size(span) {
    const double inset = std::min(d.width * .46, 1.17 * size);
    x = std::clamp(lane, d.left + inset, d.left + d.width - inset);
    direction = x < d.left + d.width / 2 ? 1 : -1;
    offset = std::min(.52, 1.27 * size / std::max(d.height, 1.));
    stop = std::clamp(size * .67 / std::max(d.height, 1.), .145, .33);
    const double rate = std::clamp(1.08 * std::sqrt(tempo), .73, 1.32);
    cycles = std::max(3., std::round(rate * plan.running() - stop - offset)) + stop + offset;
}
void VerticalRun::advance(double dt) {
    if (std::isfinite(dt))
        time += std::clamp(dt, 0., .08);
}
VerticalRun::Frame VerticalRun::sample(double seconds) const {
    const double run = plan.running(), u = std::clamp(seconds / run, 0., 1.);
    const double lap = cycles * (.37 * u + .63 * u * u) - offset;
    double stride = run * (2.95 * u + 1.23 * u * u), yaw = direction * pi;
    const double elapsed = std::max(0., seconds - run), t = std::min(1., elapsed / plan.landing());
    const double speed = u * (1 - std::pow(std::clamp((u - .96) * 25, 0., 1.), 2));
    double y, repeat = 0;
    if (elapsed <= 0) {
        const double laps = std::max(0., std::floor(lap)), local = (lap - laps) * screen.height;
        y = screen.top + screen.height - local;
        if (local > screen.height / 2)
            repeat = screen.height; // from the top onto the bottom of this same display
        else if (laps > 0)
            repeat = -screen.height;
    } else {
        const double length = std::min(.32, plan.landing() * .25), braking = std::min(1., elapsed / length);
        const double coast = std::min(.245, cycles / run * 1.63 * length / 3);
        y = screen.top + screen.height - (stop + coast * (1 - std::pow(1 - braking, 3))) * screen.height;
        yaw -= direction * (pi - .23) * ramp(0, .25, t);
        stride += 5.41 * length * (braking - .5 * braking * braking);
    }
    const double weave = std::sin(u * pi) * std::sin(2 * pi * lap * .23) * size * .083;
    return {{x + weave, y}, stride - std::floor(stride), yaw, std::max(0., speed), elapsed > 0 ? int(plan.end) : 0, t, repeat, lap * screen.height};
}
void VerticalRun::pose(SCCompanion *engine) const {
    const auto f = sample(time);
    sc_sprint_pose(engine, f.phase, f.intensity, f.anchor, f.yaw, f.end, f.endPhase);
}

double ScreenEdge::inward(SCPoint p) const {
    return side == Left ? p.x - area.left : side == Right ? area.left + area.width - p.x : area.top + area.height - p.y;
}
SCPoint ScreenEdge::anchor(double position, double outside, double size) const {
    if (side == Bottom)
        return {std::clamp(position, area.left + .84 * size, area.left + area.width - .84 * size), area.top + area.height + size * outside};
    const double y = std::clamp(position + .37 * size, area.top + 1.17 * size, area.top + area.height - .23 * size);
    return {area.left + (side == Right ? area.width : 0) - facing() * outside * size, y};
}
bool ScreenEdge::operator==(const ScreenEdge &other) const { return side == other.side && same(area, other.area); }
std::optional<ScreenEdge> ScreenEdge::find(SCPoint p, double size, SCDisplay home, const vector<SCDisplay> &all, bool bottom, double threshold) {
    const double right = home.left + home.width, base = home.top + home.height;
    if (size <= 0 || home.width <= 1.86 * size || home.height <= 1.5 * size || p.x < home.left - .1 || p.x > right + .1 ||
        p.y <= home.top + std::max(30., .43 * size) || p.y > base + .1)
        return {};
    Side side;
    if (p.x - home.left <= threshold)
        side = Left;
    else if (right - p.x <= threshold)
        side = Right;
    else if (bottom && base - p.y <= threshold)
        side = Bottom;
    else
        return {};
    const ScreenEdge edge{side, home};
    // Reserve the whole path, including the tail. A neighboring display might only touch part of this edge.
    const auto a = edge.anchor(edge.along(p), 0, size);
    const SCDisplay zone = side == Bottom ? SCDisplay{a.x - 1.5 * size, base, 3 * size, 3.6 * size}
        : SCDisplay{side == Left ? home.left - 3.6 * size : right, a.y - 1.7 * size, 3.6 * size, 2.7 * size};
    for (const auto &other : all)
        if (!same(home, other) && intersects(zone, other))
            return {};
    return edge;
}

void EdgePlay::stop(SCCompanion *engine) {
    if (traveling())
        sc_edge_return(engine);
    edge.reset();
    sprint.reset();
    state = Following;
    pending = offscreen = false;
    last = -1;
    greeting = 0;
}
void EdgePlay::back(SCCompanion *engine, double now, const EdgeHabits &habits, bool greet) {
    sc_edge_return(engine);
    sprint.reset();
    state = Returning;
    start = now;
    edge.reset();
    rearm = false;
    greeting = greet ? reaction(habits.greeting, turn) : 0;
    if (greet)
        turn = (turn + 1) % int(std::size(surprises));
}
void EdgePlay::prepare(SCCompanion *engine, const SCInput &in, SCOptions o, SCDisplay home, const vector<SCDisplay> &all,
                       const EdgeHabits &h, bool allowed) {
    const double now = in.now, size = o.size * in.scale;
    const auto p = in.pointer;
    const double gap = last < 0 ? 0 : now - last, dt = std::clamp(gap, 0., .09);
    last = now;
    const bool interrupt = in.held || in.pressed || in.hold || std::abs(in.scroll) > .001;
    if (!allowed || !h.enabled || interrupt || size <= 0) {
        if (state != Following || pending)
            stop(engine);
        if (interrupt)
            rearm = false;
        return;
    }
    if (pending) {
        pending = false;
        side = p.x < home.left + home.width / 2 ? 1 : -1;
        if (std::exchange(offscreen, false) && home.height > 1.8 * size && home.width > 2 * size) {
            if (const auto plan = h.zoom.draw(random, lastEnd, false, false)) {
                const double x = home.left + home.width * (.5 - side * .30);
                sc_send(engine, {SCErrandLeave, {x, home.top + home.height + 2.35 * size}, p, p, 0});
                sprint.emplace(*plan, home, x, size, o.speed);
                state = Sprinting;
                lastEnd = plan->end;
                rearm = false;
                sprint->pose(engine);
                return;
            }
        }
        back(engine, now, h, true);
    }
    if (state == Returning) {
        if (now - start > 4 || !greeting)
            state = Following;
        return;
    }
    if (traveling() && !sc_edge_away(engine))
        return stop(engine);
    if (sprint) {
        if (!same(home, sprint->screen) || h.zoom.frequency == ZoomSettings::Off || std::abs(size - sprint->size) >= 1)
            return stop(engine);
        if (sprint->complete())
            return back(engine, now, h, false);
        sprint->advance(dt);
        sprint->pose(engine);
        return;
    }
    if (!rearm && !traveling()) {
        if (!ScreenEdge::find(p, size, home, all, h.bottom, std::max(40., size * .85)))
            rearm = true;
        return;
    }
    const double threshold = traveling() ? std::max(18., size * .38) : std::clamp(size * .086, 5., 11.);
    auto next = ScreenEdge::find(p, size, home, all, h.bottom, threshold);
    if (!next) {
        if (traveling())
            return back(engine, now, h, false);
        state = Following;
        edge.reset();
        return;
    }
    if (next != edge) {
        if (traveling())
            return back(engine, now, h, false);
        edge = next;
        start = now;
        state = Waiting;
        initial = next->along(p);
        return;
    }
    const double here = next->along(p);
    if (state == Waiting) {
        if (std::abs(here - initial) > std::max(9., size * .15)) {
            initial = here;
            start = now;
            return;
        }
        if (now - start < h.wait() || !sc_edge_depart(engine, next->anchor(here, 2.35, size)))
            return;
        state = Leaving;
        along = initial = here;
        touched = false;
        side = next->side == ScreenEdge::Bottom ? (p.x < home.left + home.width / 2 ? 1 : -1) : next->facing();
        if (h.game == EdgeHabits::Mix)
            pick = pick < 0 ? std::uniform_int_distribution<int>(0, 2)(random) : (pick + std::uniform_int_distribution<int>(1, 2)(random)) % 3;
        peek = h.game != EdgeHabits::Reach && !(h.game == EdgeHabits::Mix && pick == 1);
        second = h.game == EdgeHabits::Both || (h.game == EdgeHabits::Mix && pick == 2);
        start = now;
        elapsed = idle = 0;
        rearm = false;
        return;
    }
    if (!traveling())
        return;
    if (std::abs(here - initial) > std::max(5., size * .105))
        touched = true;
    if (std::abs(here - initial) > std::max(95., 1.85 * size) || now - start > 12 || gap > .55)
        return back(engine, now, h, false);
    along += (here - along) * (1 - std::exp(-dt / .11));
    if (state == Leaving)
        return;
    elapsed += dt * o.speed;
    idle += dt * o.speed / sc_clip(SCIdle).seconds;
    if (state == Hiding) {
        if (elapsed < .11)
            return;
        if (auto plan = h.zoom.draw(random, lastEnd, false, false)) {
            lastEnd = plan->end;
            const double margin = std::min(home.width * .35, std::max(1.36 * size, home.width * .157));
            const double lane = next->side == ScreenEdge::Bottom ? along : home.left + (next->side == ScreenEdge::Left ? margin : home.width - margin);
            sprint.emplace(*plan, home, lane, size, o.speed);
            state = Sprinting;
            sprint->pose(engine);
            return;
        }
        state = peek ? Peeking : Reaching;
        elapsed = 0;
    }
    const int kind = state == Peeking ? SCFlourishPeek : SCFlourishHook;
    const double t = elapsed / sc_flourish_seconds(kind);
    const double reveal = ramp(0, .227, t) + .046 * std::exp(-std::pow((t - .25) / .084, 2));
    const bool low = next->side == ScreenEdge::Bottom;
    const double depth = mix(low ? 1.48 : 1.12, low ? .245 : .058, peek && state == Reaching ? 1 : reveal);
    sc_edge_pose(engine, kind, std::min(t, 1.), side, idle, next->anchor(along, depth, size), side * (low ? .056 : .12));
    if (t >= 1) {
        if (state == Peeking && (second || touched)) {
            elapsed = 0;
            state = Reaching;
        } else
            back(engine, now, h, true);
    }
}
void EdgePlay::finish(SCCompanion *engine, SCOutput &frame, double now, double size) {
    if (traveling()) {
        if (!sc_edge_away(engine))
            return stop(engine);
        frame.nextTick = std::min(frame.nextTick, 1. / 60);
        frame.marker = 1;
        if (state == Leaving && edge) {
            if (-edge->inward(frame.anchor) > 1.34 * size)
                state = Hiding, elapsed = 0;
            else if (now - start > 2.5)
                stop(engine);
        }
    } else if (state == Returning && now - start > .38 && frame.clip == SCIdle && frame.velocity < 3 && greeting) {
        sc_flourish(engine, greeting, side);
        greeting = 0;
        frame.nextTick = 0;
        state = Following;
    } else if (state == Waiting || state == Returning)
        frame.nextTick = std::min(frame.nextTick, 1. / 30);
}

void SpareRun::reset(SCCompanion *engine) {
    if (busy())
        sc_edge_return(engine);
    exiting.reset();
    selected.reset();
    run.reset();
}
bool SpareRun::prepare(SCCompanion *engine, double now, double since, double dt, SCDisplay screen, SCPoint pet,
                       SCPoint seat, double size, double tempo, bool allowed) {
    if (!allowed || !selected || screen.height <= 1.8 * size || screen.width <= 2 * size) {
        reset(engine);
        return false;
    }
    if (run) {
        if (run->complete() || !same(run->screen, screen) || !sc_edge_away(engine)) {
            reset(engine);
            return false;
        }
        run->advance(dt);
        run->pose(engine);
        return true;
    }
    if (exiting) {
        if (pet.y > screen.top + screen.height + 1.05 * size) {
            run.emplace(*selected, screen, lane, size, tempo);
            run->pose(engine);
        } else if (now - *exiting > 3) {
            reset(engine);
            return false;
        }
        return true;
    }
    if (since > 7)
        reset(engine);
    if (!selected || since <= 1.7 || std::hypot(pet.x - seat.x, pet.y - seat.y) >= size * 1.7)
        return false;
    exiting = now;
    lastEnd = selected->end;
    const double inset = std::min(screen.width * .38, std::max(1.8 * size, screen.width * .20));
    lane = screen.left + (pet.x < screen.left + screen.width / 2 ? inset : screen.width - inset);
    sc_lure(engine, {});
    sc_send(engine, {SCErrandLeave, {lane, screen.top + screen.height + 2.4 * size}, seat, seat, 0});
    return true;
}
} // namespace win
