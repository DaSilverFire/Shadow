#pragma once
#include "Pets.hpp"
#include "LivingSafety.hpp"
#include "LivingHabit.hpp"

namespace win {
struct Prefs;
struct PetDraft;

// Only the durable choices live in this profile. A visit never becomes a
// saved custom design, a path, or a reason to silently fetch a model.
struct LivingVisit {
    wstring id, name;
    CatRef pet; // only for an imported guest
    double until = 0;
    int temperament = SCLiveNatural;
    int minutes = 0;
    // Only explicit return invitations have a wall-clock origin. Animation,
    // countdowns and same-session visits all run from the monotonic clock.
    int64_t since = 0;
    wstring token;
    std::shared_ptr<const PetDraft> recipe;
    LivingHabit habit; // private to this imported visitor, never written to its recipe
    bool repeats() const { return since > 0; }
    bool active(double t) const;
    double remaining(double t) const;
    int minutesLeft(double t) const { return int(std::ceil(remaining(t) / 60.)); }
};
struct LivingPiece {
    unsigned key = 0;
    int kind = SCLiveEmpty, display = 0;
    double u = .5, v = .85; // fractions of the chosen work area
    int size = 100, tint = -1;
    bool perch = false;
    bool operator==(const LivingPiece &) const = default;
    bool valid() const {
        return key > 0 && key <= 0x7fffffff && kind >= SCLiveBedItem && kind <= SCLiveBoxItem &&
               display >= 0 && display < SCLiveScreenLimit && u >= 0 && u <= 1 && v >= 0 && v <= 1 &&
               size >= 60 && size <= 180 && tint >= -1 && tint <= 0xffffff;
    }
};
struct LivingSetup {
    static constexpr int durations[]{0, 5, 15, 30, 60};
    static constexpr int extra = SCLivePetLimit - 1;
    std::array<wstring, extra> residents;
    std::array<LivingVisit, extra> visitors;
    std::map<wstring, int> temperaments;
    vector<LivingPiece> furniture{{1, SCLiveBedItem, 0, .19, .84}, {2, SCLiveToyBoxItem, 0, .80, .84}};
    bool enabled = false, windows = true, spontaneous = true, pointerPlay = false;
    int button = 0; // Off, primary, secondary, middle, back, forward
    int flags(bool reduced, bool interact) const {
        return (windows ? SCLivePerches : 0) | (spontaneous ? SCLiveAutoEvents : 0) |
               (interact ? SCLiveInteract : 0) | (pointerPlay ? SCLivePointerPlay : 0) |
               (reduced ? SCLiveReduced : 0);
    }
    static bool validDuration(int n);
    wstring occupant(int index, double t) const;
    int personality(const wstring &id) const;
    bool personality(const wstring &id, int value);
    LivingHabit habit(const wstring &id) const;
    bool setHabit(const wstring &id, LivingHabit);
    const LivingPiece *piece(unsigned key) const;
    bool removeSpot(unsigned key);
    bool invite(const Prefs &, int index, const wstring &id, int minutes, double t);
    bool guest(int index, CatRef pet, wstring name, int minutes, double t);
    bool schedule(int index, int minutes, bool returns, double t, const wstring &directory = {}, int64_t wall = 0);
    void resume(const Prefs &, double t, const wstring &directory = {}, int64_t wall = 0);
    bool expire(double t);
    double nextExpiry(double t) const;
    bool dismiss(int index, const wstring &directory = {});
    void remove(const wstring &id);
    void swapPrimary(const wstring &before, const wstring &after);
    bool needs(const Prefs &, const wstring &body, double time) const;
    int place(int kind, int screen, double x, double y);
    void load(HKEY);
    void save(HKEY) const;
    vector<uint8_t> encode() const;
    static std::optional<LivingSetup> decode(const vector<uint8_t> &);

  private:
    unsigned serial = 2;
    std::map<wstring, LivingHabit> habits;
};
} // namespace win
