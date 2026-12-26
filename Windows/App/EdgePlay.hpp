#pragma once
// See EdgePlay.swift and Zoomies.swift. All coordinates and measured lengths are physical pixels.
#include "Greeting.hpp"
#include <optional>
#include <random>

namespace win {
enum class Landing { Mix, Skid, Flop, Bounce };
struct ZoomPlan {
    double seconds;
    Landing end;
    double landing() const { return end == Landing::Flop ? 1.68 : end == Landing::Bounce ? 1.38 : 1.26; }
    double running() const { return std::max(3.6, seconds - landing()); }
};
struct ZoomSettings {
    enum Frequency { Off, Rare, Sometimes, Often } frequency = Sometimes;
    enum Duration { Varied, Short, Long } length = Varied;
    Landing end = Landing::Mix;
    bool spare = true;
    bool operator==(const ZoomSettings &) const = default;
    std::optional<ZoomPlan> draw(std::mt19937 &, Landing prior, bool crosshair, bool otherDisplay) const;
};
struct EdgeHabits {
    enum Game { Mix, Peek, Reach, Both };
    bool enabled = true, bottom = true;
    Game game = Mix;
    Greeting greeting = Greeting::Surprise;
    double delay = .7;
    ZoomSettings zoom;
    bool operator==(const EdgeHabits &) const = default;
    double wait() const { return std::isfinite(delay) ? std::clamp(delay, .35, 2.5) : .7; }
};

struct ScreenEdge {
    enum Side { Left, Right, Bottom } side;
    SCDisplay area;
    double facing() const { return side == Right ? -1 : 1; }
    double along(SCPoint p) const { return side == Bottom ? p.x : p.y; }
    double inward(SCPoint) const;
    SCPoint anchor(double position, double outside, double size) const;
    bool operator==(const ScreenEdge &) const;
    static std::optional<ScreenEdge> find(SCPoint, double size, SCDisplay home, const vector<SCDisplay> &, bool bottom, double threshold);
};

class VerticalRun {
  public:
    struct Frame {
        SCPoint anchor;
        double phase, yaw, intensity;
        int end;
        double endPhase, repeatY, distance;
    };
    VerticalRun(ZoomPlan, SCDisplay, double lane, double size, double tempo);
    Frame sample(double seconds) const;
    void advance(double dt);
    bool complete() const { return time >= plan.running() + plan.landing(); }
    void pose(SCCompanion *) const;
    double repeatY() const { return sample(time).repeatY; }
    ZoomPlan plan;
    SCDisplay screen;
    double size;

  private:
    double x, direction, cycles, offset, stop, time = 0;
};

class EdgePlay {
  public:
    enum Step { Following, Waiting, Leaving, Hiding, Peeking, Reaching, Sprinting, Returning };
    explicit EdgePlay(uint32_t seed = GetTickCount()) : random(seed) {}
    void prepare(SCCompanion *, const SCInput &, SCOptions, SCDisplay home, const vector<SCDisplay> &, const EdgeHabits &, bool allowed);
    void finish(SCCompanion *, SCOutput &, double now, double size);
    void stop(SCCompanion *);
    void welcome(bool away) { pending = true, offscreen = away; }
    Step step() const { return state; }
    bool traveling() const { return state >= Leaving && state <= Sprinting; }
    double repeatY() const { return sprint ? sprint->repeatY() : 0; }

  private:
    void back(SCCompanion *, double now, const EdgeHabits &, bool greet);
    std::mt19937 random;
    Step state = Following;
    std::optional<ScreenEdge> edge;
    std::optional<VerticalRun> sprint;
    Landing lastEnd = Landing::Mix;
    double start = 0, along = 0, initial = 0, side = 1, last = -1, elapsed = 0, idle = 0;
    bool touched = false, rearm = true, second = false, pending = false, offscreen = false, peek = false;
    int pick = -1, greeting = 0, turn = 0;
};

/// A single roll when the pet leaves for a spare display. Window polling never rerolls it.
class SpareRun {
  public:
    bool busy() const { return exiting || run.has_value(); }
    double repeatY() const { return run ? run->repeatY() : 0; }
    void reset(SCCompanion *);
    void consider(const ZoomSettings &s) { selected = s.draw(random, lastEnd, false, true); }
    bool prepare(SCCompanion *, double now, double since, double dt, SCDisplay, SCPoint pet, SCPoint seat,
                 double size, double tempo, bool allowed);

  private:
    std::mt19937 random{GetTickCount()};
    std::optional<ZoomPlan> selected;
    std::optional<VerticalRun> run;
    Landing lastEnd = Landing::Mix;
    std::optional<double> exiting;
    double lane = 0;
};
} // namespace win
