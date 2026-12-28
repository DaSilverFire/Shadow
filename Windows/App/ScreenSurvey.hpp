#pragma once
#include "World.hpp"

namespace win {
// Windows can put a non-activating region selector above the current app.
// Recognize only the clipping surfaces, never a normal Snipping Tool editor.
struct RegionSelector {
    static bool matches(const Program &, bool coversDisplay, LONG_PTR style, LONG_PTR extended,
                        bool maximized, bool foreground);
    static bool visible(HWND, const Program *front = nullptr);
};
// Only visible frames, application IDs and Windows playback state participate.
// No window titles, screen contents or media metadata.
enum class Playback { Unknown, Playing, Paused };
struct FullWindow {
    uintptr_t window = 0;
    DWORD owner = 0;
    int screen = -1;
    wstring exe, appId;
    bool operator==(const FullWindow &) const = default;
};
struct ScreenMap {
    vector<FullWindow> full;
    std::set<int> blocked, paused, browserVideo;
    HWND selector = nullptr;
    bool operator==(const ScreenMap &) const = default;
    struct Protection {
        std::set<int> blocked;
        int foreground = -1;
        int movie(int pointer) const { return blocked.contains(pointer) ? pointer : foreground; }
    };
    Protection protection(const Program &, int display, bool fullscreen) const;
    void expire();
    bool confirmedPause(const Program &) const;
    std::set<int> occupied() const;
    static bool covers(RECT, const SCDisplay &);
    static bool browser(const wstring &exe);
    static bool dedicatedPlayer(const wstring &exe);
    static bool player(const wstring &exe);
};
class VideoGuard {
  public:
    struct Reading {
        FullWindow surface;
        Playback state = Playback::Unknown;
        uintptr_t session = 0;
    };
    static constexpr double lifetime = .66;
    ScreenMap apply(const vector<Reading> &, double time, double sampled = -1);
    double deadline() const { return expires; }
    static double delay(double requested, double deadline, double time) {
        return deadline > 0 ? std::min(requested, std::max(0., deadline - time)) : requested;
    }

  private:
    struct Seen {
        FullWindow surface;
        uintptr_t session = 0;
        bool playing = false;
        double since = -1;
    };
    std::map<int, Seen> last;
    double expires = 0;
};

// Window enumeration and the WinRT media service run on a worker. Results
// from before a monitor change or screen lock are never applied later.
class ScreenSurvey {
  public:
    explicit ScreenSurvey(HANDLE wake);
    ~ScreenSurvey();
    ScreenSurvey(const ScreenSurvey &) = delete;
    void watch(const vector<Display> &, bool enabled);
    void refresh();
    bool take(ScreenMap &);
    double delay(double requested) const {
        return VideoGuard::delay(requested, deadline, now());
    }

  private:
    double deadline = 0; // desktop thread only
    struct State;
    std::shared_ptr<State> state;
    HANDLE worker = nullptr;
    static DWORD WINAPI run(void *);
};
} // namespace win
