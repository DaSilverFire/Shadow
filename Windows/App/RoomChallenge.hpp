#pragma once
#include "Foley.hpp"
#include "PlayRecords.hpp"
#include "Toys.hpp"

namespace win {
// Point coordinates, measured from the bottom of the floor. Nothing in a
// saved round depends on the scale, shape or current size of its window.
struct GameBoard {
    double w, h;
    double ceiling() const { return std::max(64., h - 86); }
    double scale() const { return std::min({1.24, w / 480, ceiling() / 215}); }
    double pitch() const { return std::min(173., w * .28); }
    Spot lane(double i) const { return {w * .5 + (i - 1) * pitch(), std::max(34., ceiling() * .245)}; }
    int nearest(double x) const { return x < lane(.5).x ? 0 : x > lane(1.5).x ? 2 : 1; }
    double strideX() const { return std::min({123., w / 5.45, ceiling() / 2.45}); }
    double strideY() const { return std::min(strideX() * .78, (ceiling() - 24) / 3.25); }
    double gardenScale() const { return strideX() / 109; }
    Spot stone(int i) const {
        return {w * .5 + (i % 5 - 2) * strideX(), ceiling() * .47 + (i / 5 - 1) * strideY()};
    }
};

struct GameBeat {
    Noise sound = Noise::None;
    bool count = false;
    std::optional<Spot> point, mark;
};

struct GameHint {
    wstring words;
    int pressed = -1;
    bool ready = true;
};

class RoomChallenge {
  public:
    RoomChallenge(RoomGame, std::mt19937 &);
    static constexpr const wchar_t *notes[] = {L"Star", L"Heart", L"Moon"};
    static constexpr int steps[] = {-1, 5, -5, 1}; // left, up, down, right
    static void icon(Ui &, RoomGame, Spot, double width, int bell = 0);
    bool animating(bool reduced) const;
    Spot guide(GameBoard) const;
    GameHint hint(bool reduced) const;
    std::optional<int> key(GameBoard, Spot, const Input &, bool reduced) const;
    GameBeat choose(int index, GameBoard, bool reduced);
    GameBeat advance(double dt, GameBoard, int score, bool reduced, std::mt19937 &);
    void below(Ui &, const Floor &) const;
    void above(Ui &, const Floor &, double clock, bool reduced) const;

    // The valid moves are shared by the board highlight, keyboard, accessible
    // buttons and point hit tests. The actual path belongs to the player.
    bool canStep(int direction) const;
    int cell() const { return post.cell; }
    bool carrying() const { return post.carrying; }
    int goal() const { return carrying() ? map().box : map().letter; }
    bool flower(int i) const { return i >= 0 && i < 15 && (map().flowers & (1u << i)); }
    int starLane() const { return stars.lucky; }
    int rainLane() const { return stars.rain; }

  private:
    RoomGame game;
    struct {
        std::array<int, 5> tune{};
        int count = 1, cursor = 0, lane = 1;
        double nextCue = .42, age = 1;
        bool response = false, nextVerse = false, mistake = false;
        int lit() const { return age < .42 ? lane : -1; }
    } bells;
    void extend(std::mt19937 &);
    GameBeat ring(int i);
    struct {
        int lane = 1, lucky = 0, rain = 1;
        double progress = 0, rest = 0, basket = 1, from = 1, slide = 1;
        bool missed = false, started = false;
    } stars;
    GameBeat finishFall(GameBoard);
    struct Map {
        int start, letter, box;
        unsigned flowers;
        Map reflected() const;
    };
    struct {
        std::array<Map, 3> route{};
        int level = 0, cell = 0, lastMove = -1;
        double wait = 0;
        bool carrying = false, pending = false;
    } post;
    const Map &map() const { return post.route[post.level]; }
};
} // namespace win
