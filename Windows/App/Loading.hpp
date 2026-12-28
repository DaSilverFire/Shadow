#pragma once
#include "Studio.hpp"

namespace win {
// Follow only a newly foregrounded application's initial input wait. No
// process list, names, window text, persistent handles or background timer.
struct Launches {
    struct App { DWORD pid; double deadline; };
    vector<App> active;
    DWORD last = 0;
    double next = 0;
    void foreground(DWORD pid, double now, bool (*starting)(DWORD)) {
        if (std::exchange(last, pid) == pid || !pid || active.size() >= 8)
            return;
        for (const auto &app : active)
            if (app.pid == pid)
                return;
        if (starting(pid)) {
            active.push_back({pid, now + 90});
            next = now + .05;
        }
    }
    bool waiting(double now, bool (*starting)(DWORD)) {
        if (!active.empty() && now >= next) {
            std::erase_if(active, [&](const App &app) { return now >= app.deadline || !starting(app.pid); });
            next = now + .05;
        }
        return !active.empty();
    }
};

/// Windows reports both a wait and an app-starting cursor. Treat short
/// gaps between them as a single load. An interrupted load stays cancelled.
struct LoadWatch {
    double since = -1, until = -1;
    bool cancelled = false, chaseNext = true;
    SCWaitStyle style = SCWaitOff;
    bool pending() const { return since >= 0 && !cancelled; }
    void reset() {
        since = until = -1;
        cancelled = false;
        style = SCWaitOff;
    }
    SCWaitStyle step(double now, bool busy, bool allowed, bool interrupt, bool reduce) {
        if (busy)
            until = now + .084;
        if (now >= until) {
            reset();
            return style;
        }
        if (since < 0)
            since = now;
        cancelled |= !allowed || interrupt;
        if (cancelled)
            style = SCWaitOff;
        else if (style == SCWaitOff && now - since >= .080) {
            style = !reduce && chaseNext ? SCWaitChase : SCWaitSpinner;
            if (!reduce)
                chaseNext = !chaseNext;
        }
        if (reduce && style == SCWaitChase)
            style = SCWaitSpinner;
        return style;
    }
};

/// Same coordinates as LoadingChase.swift, with Y increasing down on Windows.
struct LoadingChase {
    static constexpr int count = 5, frames = 16;
    double time = 0, spread = 0;
    bool interrupted = false;
    bool active() const { return spread > 0; }
    static bool canStart(int clip) {
        switch (clip) {
        case SCIdle: case SCLoading: case SCSit: case SCWalk: case SCRun:
        case SCTrot: case SCCanter: case SCTiptoe: case SCListen: return true;
        default: return false;
        }
    }
    double extension() const { return spread + .041 * std::sin(2 * pi * spread); }
    void followWait(double elapsed, int wait, int clip, double speed, bool free, bool reduced, bool interrupt) {
        if (!free || reduced || wait == SCWaitLongDog) {
            *this = {};
            return;
        }
        advance(elapsed, wait == SCWaitChase && (active() || canStart(clip)), speed, interrupt);
    }
    void advance(double dt, bool running, double speed, bool interrupt = false) {
        if (!running && !active())
            return;
        const double elapsed = std::clamp(dt, 0., .084), rate = std::clamp(speed, .78, 1.5);
        interrupted = !running && (interrupt || interrupted);
        const double velocity = running ? rate / .64 : interrupted ? -1. / .135 : -rate / .52;
        spread = std::clamp(spread + elapsed * velocity, 0., 1.);
        if (!active()) {
            *this = {};
            return;
        }
        time = std::fmod(time + elapsed * rate * (.64 + .36 * spread), 2.4);
    }
    double ease(double a, double b) const {
        const auto x = std::clamp((extension() - a) / (b - a), 0., 1.);
        return x * x * (3 - 2 * x);
    }
    double opacity() const { return 1 - ease(.549, .67); }
    double scale() const { return 1 - .92 * ease(.168, .682); }
    double squash() const {
        return .142 * std::sin(pi * ease(.06, .32)) - .052 * std::sin(pi * ease(0, .113));
    }
    struct Runner { double x, y, angle, scale, opacity, pull; int frame; };
    Runner runner(int i) const {
        const double fraction = double(i) / count, delay = .131 * fraction, open = ease(.061 + delay, .802 + delay);
        const double pull = std::clamp((extension() - delay) / (1 - delay), 0., 1.);
        const double hop = std::sin(pi * open), r = .313 * open + .066 * hop;
        const double a = 2 * pi * (time / 2.4 + fraction) - .25 * (1 - open);
        const double stride = 6 * time / 2.4 + fraction;
        return {r * std::sin(a), -r * std::cos(a), a, .383 * (.17 + .83 * open + .195 * hop),
                ease(.287 + delay, .446 + delay), pull, int((stride - std::floor(stride)) * frames) % frames};
    }
};

/// Five runners reuse a single set of 16 actual run poses. Once separated,
/// only the composition changes. The stage still needs just one readback.
class LoadingArt {
    std::array<std::shared_ptr<Studio::Canvas>, LoadingChase::frames> poses;
    std::shared_ptr<Studio::Canvas> main;
    uint64_t serial = 0;
    int pixels = 0;
    std::array<float, 3> ink{};
    bool joined = false;
  public:
    void clear() { if (serial) *this = {}; }
    bool draw(Studio &, Studio::Canvas &, const Cat &, const SCPortrait &, D2D1_POINT_2F root, const LoadingChase &);
    bool liquid() const { return joined; }
    int cached() const {
        return int(std::count_if(poses.begin(), poses.end(), [](const auto &p) { return bool(p); }));
    }
};
} // namespace win
