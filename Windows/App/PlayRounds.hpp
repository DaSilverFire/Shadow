#pragma once
#include "RoomChallenge.hpp"

namespace win {
struct Round {
    RoomGame game = RoomGame::None;
    int score = 0, attempts = 0;
    bool picking = false;
    std::optional<bool> found;
    bool recorded = false, newBest = false;
    double seconds = 0;
    int goal() const {
        return game == RoomGame::Bubbles ? 12 : game == RoomGame::Bells ? 4 : game == RoomGame::Stars ? 8 : 3;
    }
    int result() const;
    static wstring resultLabel(RoomGame, int);
    bool active() const { return game != RoomGame::None; }
    bool finished() const { return active() && score == goal(); }
    const wchar_t *prompt() const;
    static const wchar_t *title(RoomGame);
};

// All positions are in floor points. The shelf, keyboard and direct
// manipulation share the same items, timing and scoring.
class PlayRounds {
  public:
    PlayRounds(Ball &ball, Toys &toys, uint32_t seed = GetTickCount())
        : ball(ball), toys(toys), rng(seed) {}
    void resize(double width, double height);
    void reset();
    void release() {
        dragged = SCRoamNone;
        didDrag = false;
    }
    void give(Item, const Spot *at = nullptr);
    void start(RoomGame);
    void assist(int index = 0);
    void input() { quiet = 0; }
    void selectPet(const wstring &name) { pet = name; }
    void setup(Spot mouse, double time, bool reduce, bool solo);
    void update(const Floor &, const SCOutput &, double dt);
    SCLure lure(const Floor &, SCLure classic) const;
    Ball::Response handle(const Input &, Spot at, bool here);
    void below(Ui &, const Floor &) const;
    void above(Ui &, const Floor &) const;
    bool busy() const { return dragged != SCRoamNone; }
    bool out(Item) const;
    bool needsFrame() const;
    bool showsBall() const { return !round.active() || round.game == RoomGame::Toss; }
    Item focus() const { return attending; }
    Item offered() const { return guest; }
    const Round &progress() const { return round; }
    const RoomChallenge *challenge() const { return activity ? &*activity : nullptr; }
    std::optional<Spot> guide() const;
    bool saveResult(PlayRecords &);
    Spot boxCenter(int i) const;
    // Predict the same boundary update() will apply, without advancing the game.
    double petHeight(double height, double elapsed) const;
    Spot goal() const { return target; }
    int clue() const { return answer; }
    vector<Spot> centers() const;
    Spot mouse() const { return runner; }
    double mouseTurns() const { return reduced ? 0. : axleTurns; }
    struct Peek {
        Spot at;
        double lift = 0, turns = 0;
    };
    Peek peek(int i) const;
    Spot plume() const { return feather; }
    Noise effect() { return std::exchange(sound, Noise::None); }
    wstring said;
    static bool swept(Spot a, Spot b, Spot center, double scale);
    static const wchar_t *name(Item, SCSpecies);
    static const wchar_t *help(Item, SCSpecies);

  private:
    Ball &ball;
    Toys &toys;
    Round round;
    std::optional<RoomChallenge> activity;
    std::mt19937 rng;
    std::map<wstring, ToyBag> bags;
    wstring pet;
    double w = 0, h = 0, clock = 0, now = 0, unit = 1;
    Spot pointer;
    Noise sound = Noise::None;
    bool reduced = false, spontaneous = false;
    Item guest = SCRoamNone, attending = SCRoamNone, dragged = SCRoamNone;
    double attention = 0, quiet = 0;
    bool didDrag = false;
    Spot grab;
    struct Bubble {
        Spot base;
        double height, life, phase, radius;
        Spot center() const { return base + Spot{0, height}; }
    };
    struct Burst {
        Spot at;
        double age = 0;
    };
    vector<Bubble> bubbles;
    vector<Burst> sparks;
    bool windup = false, plumed = false;
    Spot runner, velocity, perch, feather, sway;
    double direction = 1, winding = 0, windRest = 0, axleTurns = 0, jingle = 0, actionPause = -1;
    Spot target;
    std::optional<Spot> previous;
    double delay = 0, curtain = 0, rowProgress = 0;
    bool showingBoxes() const { return round.game == RoomGame::Find && !round.finished(); }
    double nextRow(double elapsed) const;
    static double rowEase(double u) { return u * u * (3 - 2 * u); }
    int answer = -1, choice = -1;
    double safe() const { return std::max(90., h - 88); }
    double random(double low, double high) {
        return std::uniform_real_distribution<double>(low, high)(rng);
    }
    Spot within(Spot, double margin = 41, double head = 0) const;
    void lookAround(double dt);
    void attend(Item item) {
        attending = item;
        attention = 6.5;
    }
    void withdraw();
    void place(Item, const Spot *);
    void burst(Spot);
    void blow(const Spot *, int);
    void pop(int);
    void beat(const GameBeat &);
    void win(Spot, Noise cue = Noise::None);
    void pick(int);
    void hide();
    void nextTarget();
    Spot crate(int i) const;
    double featherHeight() const { return std::min(feather.y - 14, 39 + unit * 12); }
};
} // namespace win
