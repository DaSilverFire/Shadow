#include "Front.hpp"

namespace win {
namespace {
// Reserved below CatFrom and above the existing cursor commands.
enum Action : UINT {
    OpenStudio = 512,
    Timer,
    StartFocus,
    NextSession,
    PauseTimer,
    EndTimer,
    OpenLiving,
    StopLiving,
    NewYearSparkles,
    FirstTrick = 560
};
void item(HMENU menu, UINT code, const wstring &label, bool checked = false, bool enabled = true) {
    AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : 0) | (enabled ? 0 : MF_GRAYED), code,
                label.c_str());
}
} // namespace

void Front::showStudio(Pages::Tool tool, int trick) {
    // A tray shortcut must not close an unfinished draft, photo or game.
    if (busy || painting || importing.valid() ||
        (pages &&
         (pages->isCustomizing() || pages->inPhoto() || pages->browsing || pages->choosingFamily() ||
          (pages->page == Page::Play && pages->rounds() && pages->rounds()->progress().active()))) ||
        !open())
        return;
    pages->openTool(tool);
    page = Page::Studio;
    if (trick)
        life->play(prefs.cat, trick, now());
    window.due = 0;
}

wstring Front::timerLabel() const {
    const auto &f = life->focus;
    if (f.phase == FocusClock::Ready)
        return {};
    const wstring status = f.rest ? L" · Break" : L" · Focus";
    if (f.phase == FocusClock::Done)
        return status + L" complete";
    const int minutes = std::max(1, int(std::ceil(f.left(now()) / 60)));
    return status + (f.paused ? L" paused · " : L" · ") + std::to_wstring(minutes) + L" min";
}
void Front::studioMenu(HMENU menu) {
    const auto &f = life->focus;
    item(menu, OpenStudio, L"Open Studio");
    item(menu, OpenLiving, L"Living Desktop");
    if (program.live && program.live->enabled()) item(menu, StopLiving, L"Stop desktop pets");
    const auto tricks = CreatePopupMenu();
    bool ready = prefs.enabled && (!desktop || !prefs.pointerTheme.enabled);
#ifndef SHADOW_ROOM_PREVIEW
    if (desktop) {
        const auto state = desktop->state();
        ready = ready && desktop->clearForVisit() && !state.reduced && state.reason == Desktop::Active;
    }
#endif
    for (int k = 1; k <= sc_trick_count(); ++k)
        item(tricks, FirstTrick + k, wide(sc_trick_name(k)), prefs.routines.favorite == k, ready);
    AppendMenuW(menu, MF_POPUP, UINT_PTR(tricks),
                desktop ? L"Perform a trick" : L"Play a trick in Studio");
#ifndef SHADOW_ROOM_PREVIEW
    if (desktop)
        item(menu, NewYearSparkles, L"New Year Sparkles", false, ready);
#endif
    const auto timerMenu = CreatePopupMenu();
    item(timerMenu, Timer, L"Open focus timer");
    AppendMenuW(timerMenu, MF_SEPARATOR, 0, nullptr);
    if (f.running()) {
        item(timerMenu, PauseTimer, f.paused ? L"Resume timer" : L"Pause timer");
        item(timerMenu, EndTimer, L"End timer");
    } else if (f.phase == FocusClock::Done) {
        item(timerMenu, NextSession, f.rest ? L"Focus again" : L"Take a 5 min break");
        item(timerMenu, EndTimer, L"Dismiss");
    } else {
        item(timerMenu, StartFocus, L"Start " + std::to_wstring(prefs.routines.minutes) + L" min focus");
    }
    const auto label = timerLabel();
    AppendMenuW(menu, MF_POPUP, UINT_PTR(timerMenu), label.empty() ? L"Focus timer" : label.c_str() + 3);
}
bool Front::studioCommand(UINT command) {
    if (command > FirstTrick && command <= FirstTrick + UINT(sc_trick_count())) {
        const int kind = int(command - FirstTrick);
        if (prefs.enabled) {
#ifndef SHADOW_ROOM_PREVIEW
            if (desktop)
                desktop->perform(prefs.cat, kind);
            else
#endif
                showStudio(Pages::Tool::Tricks, kind);
        }
        return true;
    }
    auto &f = life->focus;
    const auto t = now();
    switch (command) {
#ifndef SHADOW_ROOM_PREVIEW
    case NewYearSparkles:
        if (desktop && prefs.enabled && !prefs.pointerTheme.enabled)
            desktop->perform(prefs.cat, SCTrickStarJump, true);
        return true;
#endif
    case OpenLiving:
        showStudio(Pages::Tool::Living);
        return true;
    case StopLiving:
        if (program.live && program.live->enabled()) program.live->toggle(prefs);
        refresh();
        return true;
    case OpenStudio:
        showStudio();
        return true;
    case Timer:
        showStudio(Pages::Tool::Focus);
        return true;
    case StartFocus:
        if (!f.running())
            f.start(t, prefs.routines);
        break;
    case NextSession:
        if (f.phase == FocusClock::Done)
            f.start(t, prefs.routines, !f.rest);
        break;
    case PauseTimer:
        f.pause(t);
        break;
    case EndTimer:
        f.reset();
        break;
    default:
        return false;
    }
    studioTick(t);
    window.due = panel.due = 0;
    return true;
}

double Front::studioTick(double t) {
    auto &f = life->focus;
    const bool completed = f.advance(t);
    const bool working = f.running() && !f.paused;
    const bool free = !painting && !busy && !importing.valid() && !photo && !downloads->busy() &&
                      (!pages || pages->visitSafe(t));
    const bool studioVisible = pages && pages->page == Page::Studio &&
                               ((isWindowOpen() && !IsIconic(window.handle)) ||
                                (panel.handle && IsWindowVisible(panel.handle)));
    bool canVisit = !prefs.pointerTheme.enabled && free && !working && !completed;
#ifndef SHADOW_ROOM_PREVIEW
    if (desktop) {
        if (working != focused)
            desktop->focus(working);
        if (canVisit && prefs.routines.every && t >= life->rotation.due) {
            LASTINPUTINFO last{sizeof last};
            canVisit = desktop->mayRotate() && !isWindowOpen() &&
                       (!panel.handle || !IsWindowVisible(panel.handle)) && GetLastInputInfo(&last) &&
                       GetTickCount() - last.dwTime > 2000;
        }
    }
#endif
    if (!desktop && canVisit && prefs.routines.every && t >= life->rotation.due) {
        const auto active = GetForegroundWindow();
        canVisit = active && (active == window.handle || active == panel.handle) && !IsIconic(active);
    }
    focused = working;
    if (completed) {
        // No queued surprise on a later unlock or after leaving a game.
        if (free && prefs.enabled && !prefs.pointerTheme.enabled && t - f.end < 3 && (!pages || !pages->ui.reduced)) {
            if (studioVisible) {
                const auto active = GetForegroundWindow();
                if (active && (active == window.handle || active == panel.handle))
                    life->play(prefs.cat, prefs.routines.favorite, t);
            }
#ifndef SHADOW_ROOM_PREVIEW
            else if (desktop && desktop->mayRotate())
                desktop->perform(prefs.cat, prefs.routines.favorite);
#endif
        }
        window.due = panel.due = 0;
    }
    if (life->rotation.advance(prefs, t, canVisit)) {
        program.changed();
        window.due = panel.due = 0;
    }
    if (program.badge) {
        const auto badge = timerLabel();
        if (badge != lastBadge) {
            lastBadge = badge;
            program.badge();
        }
    }
    // MsgWait treats long sleeps as infinite. Wake only at the next real
    // minute change, visit or deadline even when all pages are unloaded.
    double next = 3600;
    if (working) {
        const double left = f.left(t);
        next = left - std::max(0., std::ceil(left / 60) - 1) * 60;
    }
    if (life->rotation.interval)
        next = std::min({next, 900., std::max(.01, life->rotation.due - t)});
    return std::max(.01, next);
}
} // namespace win
