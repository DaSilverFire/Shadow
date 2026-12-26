#pragma once
// While somebody writes, a pet who is in the way walks out of the box that is written in, and waits
// beside it until the mouse is used again. Windows is only asked where that box is and whether it is
// for a password. Never what stands in it, or which keys were pressed. The counterpart of
// TypingSpace.swift.
#include "Base.hpp"
#include <optional>

namespace win {
/// What has the keyboard, as far as he is concerned.
struct Field {
    enum Kind { Unknown, Box, Other, Secret } kind = Unknown;
    SCDisplay box{};
    /// Asks Windows, which can take a moment. For one thread, which also has to let go of it.
    static std::function<Field()> asker();
    /// Where his feet go if he or the pointer covers it, or nothing. `size` counts at 96 dots to the
    /// inch, and everything else is in pixels.
    std::optional<SCPoint> seat(SCPoint root, SCPoint pointer, double size, double scale, const SCDisplay &open, bool nearText) const;
};

class WritingSpace {
  public:
    using Look = std::function<Field()>;
    explicit WritingSpace(Look);
    ~WritingSpace();
    WritingSpace(const WritingSpace &) = delete;
    /// What the fingers did last stays there after they have been lifted. Only what they do now, or
    /// have just done, comes before writing.
    static bool isFree(const SCGesture &g, double now) { return !g.live && (g.kind == SCGestureNone || now - g.at > .7); }
    /// Somebody turned to something else.
    void clear();
    /// Called for every step, with how many keys have been pressed so far. Gives back where he
    /// should be, for as long as he should.
    std::optional<SCPoint> step(const SCInput &, uint32_t count, SCPoint root, double size, const SCDisplay &open, const std::function<bool()> &overText);
    /// It is a password, and nothing to tap along to.
    bool movedAside() const { return parked.has_value(); }
    bool secret() const { return hidden; }

  private:
    struct Asking;
    static DWORD WINAPI run(void *);
    const std::shared_ptr<Asking> asking;

    uint32_t question = 0, previous = 0;
    bool known = false, asked = false, waiting = false, hidden = false;
    int count_ = 0; // keys in a row
    double lastKey = -1e9, recentText = -1e9, pressedAt = -1e9, dimensions = 0;
    SCPoint near_{}, start{}, corner{};
    std::optional<Field> field;
    std::optional<SCPoint> parked;
};
} // namespace win
