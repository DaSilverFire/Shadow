#pragma once
// The one on the desktop. He has a thread of his own, so that nothing the app's window does can
// hold him up: for every refresh it asks where the pointer is, lets the engine take a step, and
// shows him. The counterpart of Desktop.swift.
#include "Pointer.hpp"
#include "Prefs.hpp"
#include "Senses.hpp"
#include "Stage.hpp"
#include "Voice.hpp"
#include "World.hpp"
#include "Writing.hpp"
#include <set>

namespace win {
/// Where the hand is. Tests bring one of their own.
struct Hand {
    virtual ~Hand() = default;
    virtual bool pointer(POINT &p) { return GetCursorPos(&p) != FALSE; }
    virtual uint32_t held();
    virtual Program front() { return Program::inFront(); }
    virtual bool plays(const Program &p) { return isGame(p); }
    virtual bool real() const { return true; }
    /// What has the keyboard, and whether the pointer is the one for text.
    virtual WritingSpace::Look field() { return Field::asker(); }
    virtual bool overText();
    /// Called after every picture.
    virtual void shown(const Stage &, const SCOutput &, double) {}
    virtual void add(Senses::Heard &, SCGesture &, SCWorld &, double) {}
};

// A menu choice can arrive while its own popup is closing. Only the same
// pet may play it, and the next real click or scroll cancels the request.
struct CostumeRequest {
    wstring pet;
    int kind = 0;
    double until = 0;
    int ready(const wstring &who, int worn, const SCInput &in, bool safe, double still) {
        if (!kind)
            return 0;
        if (in.now >= until || pet != who || kind != worn || in.pressed || in.scroll) {
            *this = {};
            return 0;
        }
        return safe && !in.held && still > .17 ? kind : 0;
    }
};

class Desktop {
  public:
    enum Reason { Active, Disabled, Game, Screen, Excluded, OwnCursor, Crosshair };
    struct State {
        Reason reason = Disabled;
        bool watching = false, reduced = false;
        bool cursorAvailable = true; // or the arrow can't be changed on this computer
        bool drawing = true;         // or there is no way to draw him
        bool operator==(const State &o) const {
            return reason == o.reason && watching == o.watching && reduced == o.reduced && cursorAvailable == o.cursorAvailable && drawing == o.drawing;
        }
        const wchar_t *words() const;
    };
    /// `changed` is called on his thread when his state is another one.
    Desktop(const Prefs &, std::function<void()> changed, std::unique_ptr<Hand> hand = std::make_unique<Hand>());
    ~Desktop();
    void use(const Prefs &);
    void request(int clip);
    void playCostume(const wstring &pet, int kind);
    void pop(); // the trick with the balloon, which is no clip of its own
    State state() const;
    /// Every pointer of Windows is the dot at the moment.
    bool hasDot() const { return isDotted; }
    /// Windows of ours, where he is on the page himself.
    void home(HWND, bool);
    void displaysChanged() { tell(Displays); }
    void pointersReloaded() { tell(Pointers); }
    void powerChanged() { tell(Power); }
    void away(bool); // locked, or asleep
    SCGesture gesture() const { return senses ? senses->gesture() : SCGesture{}; }

  private:
    enum { Settings = 1, Displays = 2, Pointers = 4, Power = 8, Away = 16 };
    enum class Outing { None, Leaving, Gone, Watching };
    void tell(uint32_t what);
    static DWORD WINAPI begin(void *);
    void run();
    void hear();
    void consider(bool sure);
    void enter(Reason, const Program &);
    double tick();
    double roam();
    double listen();
    void makeWay(const Program &);
    void setOut(const Retreat &, double t);
    SCErrand errand(SCPoint eye) const;
    void goAway();
    void comeBack();
    void vanish();
    void change();
    void ride(POINT mouse, double t);
    bool mind(POINT, bool moved, double elapsed);
    bool isHome(POINT) const;
    void noted(const SCOutput &);
    void publish();
    SCWorld world() const;
    void tell(SCWorld);
    UINT dpiAt(int display) const;

    std::unique_ptr<Hand> hand;
    std::function<void()> changed;
    HANDLE thread = nullptr;
    std::atomic<bool> quit{false};
    std::atomic<uint32_t> news{0};
    std::atomic<bool> isAway{false}, isDotted{false}, popWanted{false};
    mutable std::mutex lock;
    Prefs asked;
    State told;
    int wanted = -1;
    CostumeRequest requestedCostume;
    std::set<HWND> homes;

    // From here on only his thread.
    std::unique_ptr<Senses> senses;
    std::unique_ptr<Ears> ears;
    std::unique_ptr<Studio> studio;
    std::unique_ptr<Stage> stage;
    Pointer pointer;
    TextMouse textMouse;
    EdgePlay edges;
    SpareRun spare;
    bool reduced = false;
    Battery battery;
    Menus menus;
    Manners manners;
    Prefs prefs;
    CatRef cat;
    bool coming = false; // another one, who is still being opened
    std::unique_ptr<WritingSpace> writing;
    uint32_t typed = 0, typedSoFar = 0; // as far as he may know, and all in all
    SCCompanion *engine = nullptr;
    SCPortrait portrait{};
    vector<Display> displays;
    Reason reason = Disabled;
    Outing outing = Outing::None;
    Retreat retreat;
    HWND game = nullptr;
    int gameDisplay = -1;
    SCPoint departure{};
    double stature = 1, lastTick = 0, lastMoved = -10, considered = -10, setOutAt = 0, foundGameAt = 0, arrowMovedAt = -10, retryAt = 0;
    double lifted = 0; // how long the hand has been off, for the battery
    POINT last{LONG_MIN, LONG_MIN};
    uint32_t reports = 0, volume = 0, front = 0;
    CostumeRequest pendingCostume;
    int pending = -1, display = 0, mode = -1, failed = 0, saidClip = -1;
    bool saidMenu = false;
    bool dotted = false, suppressed = false, moving = false, available = true;
    bool riding = false; // he is in the picture of the pointer
    double underAt = -10, askedAt = -10, wornAt = -10;
    Voice voice;
};
} // namespace win
