#pragma once
#include "Finish.hpp"
#include "Letters.hpp"
#include <optional>

namespace win {
struct Prefs;
struct Profile;

// No model, action clips, movement, nickname, dates or embedded mesh here.
// A look can only ever be put on its original pet, in its original body.
struct SavedLook {
    wstring title, body;
    Finish finish;
    Finish::Dye page;
    bool operator==(const SavedLook &) const = default;
    bool matches(const Prefs &) const;
    bool fits(const Prefs &) const;
    Profile dressed(const Profile &) const;
};
struct Lookbook {
    static constexpr size_t limit = 18;
    using Shelf = vector<SavedLook>;
    std::map<wstring, Shelf> shelves;
    const Shelf &forPet(const wstring &id) const;
    bool capture(const Prefs &, const wstring &name);
    struct Removal {
        wstring pet;
        size_t index;
        SavedLook look;
    };
    std::optional<Removal> remove(const wstring &id, size_t index);
    bool restore(const Removal &);
};

struct Routines {
    bool idleTricks = false;
    int minutes = 25, every = 0, favorite = SCTrickHighFive;
    static constexpr int rest = 5;
    static constexpr int sessions[]{5, 15, 25, 45, 60};
    static constexpr int intervals[]{0, 5, 15, 30, 60};
    void sanitize();
};

// Only preferences survive quitting. A running timer belongs to this session,
// including while the window is closed or the compact panel has been dismissed.
struct FocusClock {
    enum Phase { Ready, Focus, Break, Done };
    Phase phase = Ready;
    bool paused = false, rest = false;
    double end = 0, held = 0, duration = 0;
    bool running() const { return phase == Focus || phase == Break; }
    double left(double t) const { return std::clamp(paused ? held : end - t, 0., duration); }
    double fraction(double t) const { return duration > 0 ? 1 - left(t) / duration : 0; }
    void start(double t, const Routines &, bool takeBreak = false);
    void pause(double t);
    // Signal completion once, regardless of how many frames were missed.
    bool advance(double t);
    void reset() { *this = {}; }
    wstring remaining(double t, int minutes) const;
};

struct Rotation {
    double due = 0;
    int interval = 0;
    wstring showing;
    static vector<wstring> installed(const Prefs &);
    static bool next(Prefs &);
    void reset(const Prefs &, double t);
    bool advance(Prefs &, double t, bool safe);
};

struct TrickRequest {
    wstring pet;
    int kind = 0;
    double until = 0;
    bool sparkles = false;
};
struct DeskTricks {
    TrickRequest pending;
    double earliest = 0;
    bool performed = false;
    int decide(double t, double idle, const wstring &pet, const Routines &, double stand, bool safe,
               bool interrupt, bool occasional);
    static double threshold(double stand) { return std::clamp(stand * .55, .35, 4.); }
    void started(int kind, double t) {
        if (kind <= 0)
            return;
        if (pending.kind == kind)
            pending = {};
        performed = true;
        earliest = t + 90;
    }
};

// The window and tray share this state. It contains no HWND or GPU resources.
struct StudioLife {
    FocusClock focus;
    Rotation rotation;
    std::optional<Lookbook::Removal> removed;
    int trick = SCTrickHighFive;
    int side = 1;
    double started = -100;
    wstring performer;
    bool play(const wstring &pet, int kind, double t);
    bool playing(const wstring &pet, double t) const;
    double phase(const wstring &pet, double t, bool reduced) const;
};
} // namespace win
