#pragma once
// What there is to play with in the room in Play: a loose ball, of yarn for a cat and a tennis ball
// for a dog, and the toys. The same as in Yarn.swift, PlayProps.swift and Toys.swift. Everything
// here is measured in points on the floor of the room, from its bottom left, so y goes up and away
// from us.
#include "Ui.hpp"
#include "ToyBag.hpp"
#include <random>

namespace win {
/// Between the room and the engine, which counts pixels from the top left.
struct Floor {
    double k = 1, w = 0, h = 0;
    Spot up(SCPoint p) const { return {p.x / k, h - p.y / k}; }
    SCPoint down(Spot p) const { return {p.x * k, (h - p.y) * k}; }
    /// On the page.
    Spot page(Spot p) const { return {p.x, h - p.y}; }
};

/// It rolls over the same tilted floor that he walks on, so up and down is really away and toward.
class Yarn {
  public:
    static constexpr double radius = 19.7;
    static constexpr double tilt = .309; // how much of the floor's depth is seen
    void resize(const Box &room, bool reset);
    bool has(Spot, bool withThread = true) const;
    void pickUp(Spot, Spot press, double time);
    void drag(Spot, double time);
    void release(bool gently, double time = -1);
    /// Out of a mouth, down to where his feet are, with the same bounce as after a throw.
    void drop(Spot mouth, Spot feet, bool gently);
    void put(Spot);
    void aim(Spot, bool gently);
    /// A paw came down. If it caught the ball, off it goes with a little hop.
    bool swat(Spot paw, Spot way, double unit, bool both);
    /// He walked into it. `chest` is the middle of him, moving over the floor.
    bool nudge(Spot chest, Spot pace, double reach);
    void step(double elapsed);
    bool moving() const { return held || quiet < .35 || speed() > .5 || hop > 0; }
    double speed() const { return std::hypot(pace.x, pace.y); }
    Spot middle() const { return {spot.x, spot.y + (radius + hop) * .951}; }
    Spot foot() const { return spot; } // where it meets the floor
    void draw(Ui &, const Floor &, const Art &ball, bool tennis) const;

  private:
    Spot within(Spot) const;
    void push(double x, double y, double up);
    void trail();
    Spot spot, pace, target; // where it meets the floor
    // Used only when the spring has not yet stepped through the last drag.
    struct {
        Spot at, velocity;
        double time = 0;
        bool pending = false;
    } flick;
    double hop = 0, angle = 0, rising = 0, heldFor = 0, quiet = 0;
    bool held = false;
    vector<Spot> thread, prior;
    Box bounds; // y is its bottom edge
};

/// The loose ball: a hand can throw it and a paw can bat it. A cat goes after it and pounces. A dog
/// fetches it, and brings it back.
class Ball {
  public:
    /// The names of the pages lie over the top of the room. Nothing can be picked up there.
    static constexpr double head = 52;
    void resize(double w, double h, bool reset = false);
    void suit(const Cat &);
    void give(const Spot *at, double now, bool gently);
    void toss(Spot target, double now, bool gently);
    void grip(SCPortrait &, double now);
    enum Response { Ignored, Taken, Tapped }; // tapped: answered with a paw
    /// Pressing on it is not a click on the floor. Moving it, or just keeping hold for a moment,
    /// puts it in his paws. Let go with a flick it is thrown.
    Response handle(const Input &, Spot at, bool here, double now, bool gently);
    /// True if he is after it, and `lure` says where it is.
    bool animate(const SCOutput &, const SCPortrait &, const Floor &, double now, double elapsed, bool gently, SCLure &lure);
    void below(Ui &, const Floor &, const Art &yarn, const Art &tennis) const; // him
    void above(Ui &, const Floor &, const Art &tennis) const;                  // in his mouth
    void stop();
    SCHold held = SCHoldNothing;
    bool carrying() const { return carriedSince >= 0; }
    bool needsFrame() const { return yarn.moving() || pressing || carrying() || releasedAt >= 0 || chaseUntil > 0; }
    bool isBusy() const { return pressing; }
    Spot middle() const { return yarn.middle(); }
    /// What happened since it was asked the last time.
    wstring said;

  private:
    void take();
    void bringBack(const SCOutput &, const SCPortrait &, const Floor &, double elapsed, double now, bool gently);
    Yarn yarn;
    Spot press, pointer, caughtAt;
    bool ready = false, known = false, pressing = false, dog = false;
    double pressedAt = 0, beganAt = 0, w = 0, h = 0, chaseUntil = 0, carriedSince = -1, leaveAloneUntil = 0;
    double releasedAt = -1;
    std::array<double, 4> lip{};
    SCPoint lastRoot{};
    struct {
        Spot at;
        double scale = 1, seen = 0;
    } mouth;
};

// One device-local sprite set for the room, shelf, preview and desktop.
struct ToyArt {
    enum Piece {
        Shade,
        Fish0,
        Fish1,
        Fish2,
        Dot,
        Wing,
        Body,
        BoxBack,
        BoxFront,
        Tennis,
        Biscuit0,
        Biscuit1,
        Biscuit2,
        Berry0,
        Berry1,
        Berry2,
        Carrot0,
        Carrot1,
        Carrot2,
        Bamboo0,
        Bamboo1,
        Bamboo2,
        Apple0,
        Apple1,
        Apple2,
        YarnBall,
        Bubble,
        Mouse,
        Feather,
        Spark,
        Target,
        pieces
    };
    static ToyArt &get(Ui &);
    static Piece treat(SCSpecies family) {
        constexpr Piece first[] = {Fish0, Biscuit0, Berry0, Carrot0, Bamboo0, Apple0, Fish0, Biscuit0,
                                   Apple0, Berry0, Apple0, Carrot0, Biscuit0, Fish0};
        static_assert(std::size(first) == SCSpeciesCount);
        return first[family];
    }
    static Piece ball(SCSpecies family) { return canine(family) ? Tennis : YarnBall; }
    std::array<Art, pieces> arts;
    static constexpr int clockFrames = 12;
    std::array<Art, clockFrames> clockwork;
    static int mouseFrame(double turns) {
        return std::clamp(int((turns - std::floor(turns)) * clockFrames), 0, clockFrames - 1);
    }
    const Art &mouse(double turns) const {
        const auto &cell = clockwork[size_t(mouseFrame(turns))];
        return cell ? cell : arts[Mouse];
    }
    const Art &operator[](int i) const { return arts[size_t(i)]; }
    void button(Ui &, Item, Spot at, double scale, SCSpecies family) const;
    explicit ToyArt(Ui &);
};

enum class Toy { Fish, Laser, Butterfly, Box };
constexpr int toyCount = 4;
/// Lets the toys live, says what he would like best, and hears from the engine what he did about it.
class Toys {
  public:
    Toys();
    void resize(double w, double h);
    void reset();
    /// To where it is dropped, or anywhere that isn't right where he is. One that is there already
    /// is taken away again.
    void give(Toy, Spot pointer, const Spot *at = nullptr, bool gently = false);
    /// Picks one of them up. A click without a drag is still answered with a paw.
    Ball::Response handle(const Input &, Spot at, bool here);
    void letGo();
    bool isBusy() const { return picked >= 0; }
    bool isOut(Toy t) const { return out[int(t)]; }
    SCSpecies family = SCSpeciesCat;
    void putAway(Toy);
    bool occupied() const {
        return !fish.empty() || isOut(Toy::Box) || isOut(Toy::Butterfly) || isOut(Toy::Laser);
    }
    bool present(Toy t) const { return t == Toy::Fish ? !fish.empty() : isOut(t); }
    Item heldItem() const;
    SCLure animate(const SCOutput &, const Floor &, double elapsed, Item focus = SCRoamNone);
    void below(Ui &, const Floor &) const; // him
    void above(Ui &, const Floor &) const;
    bool needsFrame() const;
    wstring said;
    static const wchar_t *name(Toy, SCSpecies family = SCSpeciesCat);
    static const wchar_t *help(Toy, SCSpecies family = SCSpeciesCat);

  private:
    Spot inside(Spot, Toy) const;
    int picked = -1; // which toy a hand has hold of
    bool pickedMoved = false;
    Spot pickedAt;
    double random(double from, double to) { return std::uniform_real_distribution<double>(from, to)(dice); }
    Spot spot(Spot awayFrom, double by, double margin = 56);
    void dart();
    void runLaser(const Spot *landed, double dt);
    void runButterfly(const SCOutput &, Spot crown, Spot his, double dt);
    void boxPart(Ui &, const Floor &, bool front) const;

    std::mt19937 dice;
    bool out[toyCount] = {};
    double w = 0, h = 0, unit = 1, clock = 0;

    struct Fish {
        Spot at;
        bool turned = false;
        double high = 300, falling = 0;
        int bounces = 0;
        bool resting() const { return bounces >= 3; }
        void fall(double dt);
    };
    vector<Fish> fish;
    /// Seconds he has been at the first one. Three rounds of chewing, and it is gone.
    double eaten = 0;
    static constexpr double meal = 2.7;

    Spot dot, dashFrom, dashTo;
    double dashAge = 0, dashFor = 0, rest = 0, dark = 0;

    Spot fly, flyPace, goal;
    double height = 70, goalFor = 0, lifted = 0;
    int misses = 0;
    bool wasLeaping = false;
    double perched = 0; // seconds left of sitting on his head

    Spot box, his;
    double boxAge = 9, rock = 0;
    bool wasInside = false;
};
} // namespace win
