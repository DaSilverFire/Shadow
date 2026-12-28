#pragma once
// What the hand does: the mouse, how often a key goes down, and the fingers on a touchpad. It
// has a thread of its own, so that a quick shake isn't missed while he is being drawn. It only
// listens, by way of Raw Input. Nothing is ever held back, sent or kept.
#include "Base.hpp"

namespace win {
// The engine treats a rising held bit as a click. An asynchronous poll
// can precede or follow Raw Input by a frame, so only an actual down event
// starts a press. A poll may end a missed release. Keep a second real tap
// when two down/up pairs arrive in one slow refresh.
struct ButtonEdges {
    uint32_t held = 0, fresh = 0, pressed = 0, queued = 0;
    void event(uint32_t down, uint32_t up) {
        const auto begin = down & ~held;
        queued |= pressed & begin;
        held = (held | begin) & ~up;
        pressed |= begin;
        fresh |= begin;
    }
    std::pair<uint32_t, uint32_t> sample(uint32_t polled) {
        held &= polled | std::exchange(fresh, 0u);
        return {held, std::exchange(pressed, std::exchange(queued, 0u))};
    }
};
class Senses {
  public:
    struct Wanted {
        bool mouse = false, keys = false, fingers = false;
        bool operator==(const Wanted &o) const { return mouse == o.mouse && keys == o.keys && fingers == o.fingers; }
    };
    Senses();
    ~Senses();
    void listen(Wanted);

    /// Everything since the last time this was asked.
    struct Heard {
        vector<SCSample> trail; // oldest first
        uint32_t pressed = 0, held = 0;
        double scroll = 0;
    };
    Heard take(uint32_t polled = 0);
    SCGesture gesture() const;

    /// Set when something happens, for one who is resting.
    HANDLE stir = nullptr;
    std::atomic<uint32_t> reports{0}, keys{0}, clicks{0}; // how often. Never which, or where
    std::atomic<uint32_t> front{0};                       // goes up when another program comes to the front
    std::atomic<HWND> selector{nullptr};
    std::atomic<double> pressedAt{-10};

  private:
    static DWORD WINAPI run(void *);
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    void apply();
    void input(HRAWINPUT);
    void pad(HANDLE device, const RAWHID &);
    HANDLE thread = nullptr, begun = nullptr;
    HWND window = nullptr;
    mutable std::mutex lock;
    Wanted wanted, given;
    Heard heard;
    ButtonEdges buttons;
    bool mouseReady = false;
    SCFingers *fingers = sc_fingers_create();
    struct Glass;
    std::map<HANDLE, std::unique_ptr<Glass>> glasses; // by device
    uint32_t noticed = 0;
};
} // namespace win
