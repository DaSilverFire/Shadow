#pragma once
#include "Base.hpp"
#include "../Version.h"
#include <memory>

namespace win::updates {
inline constexpr char version[] = SHADOW_VERSION;
inline constexpr int build = SHADOW_BUILD;
enum class Phase { Idle, Checking, Current, Ahead, Manual, Available, Downloading, Ready, Preparing, Failed };
enum class Action { Check, Local, Daily, Download, Cancel, Install, Releases, Notes };
struct View {
    Phase phase = Phase::Idle;
    wstring latest, message, checked, notes;
    bool daily = false, offline = false;
    int progress = 0;
    uint64_t bytes = 0;
    bool busy() const { return phase == Phase::Checking || phase == Phase::Downloading || phase == Phase::Preparing; }
    bool badge() const { return phase == Phase::Available || phase == Phase::Ready; }
};

class Manager {
  public:
    Manager();
    ~Manager();
    const View &view() const;
    void relaunched(bool restored);
    // Called on Shadow's UI thread. Work never runs on the desktop thread.
    void perform(Action, const wstring &local = {});
    bool tick(bool safe, bool showing, bool &quit);
    double wait() const;
  private:
    struct State;
    std::unique_ptr<State> state;
};
int apply(int argc, wchar_t **argv);
void signalReady(int argc, wchar_t **argv);
} // namespace win::updates
