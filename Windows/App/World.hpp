#pragma once
// What goes on around him: programs, games, menus, displays, music, the battery and the volume.
// Ordinary playback and manual tempo use session meters only. The optional
// process-specific beat detector lives separately in GameAudio.cpp.
#include "Base.hpp"
#include <set>

namespace win {
// ---- Displays ---------------------------------------------------------------------------
struct Display {
    SCDisplay limits{}, open{}; // all of it, and what the taskbar leaves
    double scale = 1;           // 1 for 96 dots to the inch
    unsigned autoHide = 0;      // one bit per ABE_* edge on this monitor
    static vector<Display> all();
    /// The one a point is on, or nearest to.
    static int at(const vector<Display> &, SCPoint);
};

// ---- Other programs ----------------------------------------------------------------------
struct Program {
    HWND window = nullptr;
    DWORD process = 0;
    wstring path, exe; // small letters
    wstring appId;     // package application ID when supplied by Windows
    static Program inFront();
    static Program from(HWND);
    static Program processInfo(DWORD pid);
    wstring identity() const;
    static wstring fileId(wstring path);
    static bool validId(const wstring &);
    bool fills(const vector<Display> &) const;
    bool fills(const vector<Display> &, RECT frame, bool maximized, LONG_PTR style) const;
};
bool pointerConfined();
/// A game, by its place, its name, or because it has the whole display to itself.
bool isGame(const Program &);
/// What its cursor gives away: one of Windows' own, one it has made itself, or none at all.
enum class Shape { Ordinary, Own, None };
Shape shapeOf(const Program &);
bool desktopTools(const wstring &exe);

/// Notices when the program in front has a cursor of its own, and when that is over. The same as
/// Manners.swift.
class Manners {
    double signs = 0, ordinary = 0;
    int stuck = 0;
    bool observing = true;
    wstring program;
    std::map<wstring, int> times;
    double patience() const;

  public:
    bool makingWay = false;
    void enter(const Program &, bool confined);
    void forget();
    /// True if the answer has changed.
    bool look(Shape, bool moved, int reports, bool atEdge, bool pressed, double elapsed);
};
/// Where he goes while another program has the pointer: to another display to watch, or away.
struct Retreat {
    int seat = -1;
    SCPoint at{}, look{};
    bool operator==(const Retreat &) const;
    static Retreat plan(SCPoint here, double size, int game, const vector<Display> &,
                        const std::set<int> &occupied = {});
    static SCPoint outside(SCPoint, const SCDisplay &, double size);
};
/// The display with most of a window on it.
int displayOf(HWND, const vector<Display> &);
/// Windows keeps some things of its own above the windows of every program: the Start menu, the
/// search, messages, the overview of all windows. Is one of them anywhere in this place?
bool isUnderWindows(const RECT &place, POINT mouse);

/// Knows which menus are open and whether the pointer is on one. As in MenuWatch.swift: whatever
/// pops up right after a click, floats above everything and has no title is a menu.
class Menus {
    std::map<HWND, RECT> open;
    vector<HWND> before;
    double asked = -10, last = -10;

  public:
    bool isOpen() const { return !open.empty(); }
    bool expecting(double t) const { return t - last < .8; }
    /// `pressed` is when a button last went down.
    void update(double t, double pressed);
    bool holds(POINT, double scale) const;
};

// ---- Sound and power ------------------------------------------------------------------------
bool gamePlaying(DWORD process);
// Match Windows' active output to the chosen application. Only session
// metadata and meter levels are used here. No audio samples are requested.
struct PlayerOutput {
    DWORD pid = 0;
    bool audible = false;
};
PlayerOutput musicOutput(const wstring &identity, const vector<wstring> &excluded, DWORD prefer = 0);
/// Looks now and then whether a player or a browser is sending sound out, and hears when the
/// volume is changed. On a thread of its own, as Windows can take its time to answer.
class Ears {
  public:
    explicit Ears(HANDLE stir);
    ~Ears();
    void listen(bool music) { wanted = music; }
    std::atomic<bool> playing{false};
    // Negative marks an empty mailbox. A fast slider sweep may coalesce
    // notifications, but never creates a queue of separate voice requests.
    std::atomic<float> volume{-1.f};

  private:
    static DWORD WINAPI run(void *);
    HANDLE thread = nullptr, quit = nullptr, stir = nullptr;
    std::atomic<bool> wanted{false};
};
struct Battery {
    enum Event { Nothing, PluggedIn, Low, Fine };
    bool tired = false;
    bool saving = false; // Windows saves energy
    /// Look again. The first look only says how things are.
    Event look();

  private:
    bool known = false, charger = true;
};
} // namespace win
