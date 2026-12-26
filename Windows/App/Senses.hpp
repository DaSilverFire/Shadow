#pragma once
// What the hand does: the mouse, how often a key goes down, and the fingers on a touchpad. It
// has a thread of its own, so that a quick shake isn't missed while he is being drawn. It only
// listens, by way of Raw Input. Nothing is ever held back, sent or kept.
#include "Base.hpp"

namespace win {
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
        uint32_t pressed = 0;
        double scroll = 0;
    };
    Heard take();
    SCGesture gesture() const;

    /// Set when something happens, for one who is resting.
    HANDLE stir = nullptr;
    std::atomic<uint32_t> reports{0}, keys{0}, clicks{0}; // how often. Never which, or where
    std::atomic<uint32_t> front{0};                       // goes up when another program comes to the front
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
    SCFingers *fingers = sc_fingers_create();
    struct Glass;
    std::map<HANDLE, std::unique_ptr<Glass>> glasses; // by device
    uint32_t noticed = 0;
};
} // namespace win
