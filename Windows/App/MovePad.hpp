#pragma once
#include "Pets.hpp"

namespace win {
/// View-local coordinates in DIPs. Wheel movement is already in scroll points.
struct MoveInput {
    SCPoint point{};
    bool pressed = false, held = false;
    double wheel = 0;
};

/// A separate actor. Rehearsal never sends events or changes the sequence on the desktop.
class MovePad {
  public:
    static constexpr int roll = SCDragCount, dizzy = roll + 1;
    void advance(const CatRef &, double now, double width, double height, double scale, MoveInput);
    void replay(int);
    void cancel();
    bool demonstrating() const { return demo >= 0; }

    SCPortrait pose{};
    SCOutput frame{};
    int playing = -1;
    bool dragging = false;

  private:
    CatRef pet; // the engine borrows its motion model
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine{sc_create(117), sc_destroy};
    SCPoint pointer{};
    bool positioned = false;
    double lastTick = -1, start = -1;
    int demo = -1;
};
} // namespace win
