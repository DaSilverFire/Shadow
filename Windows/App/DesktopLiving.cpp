#include "DesktopLiving.hpp"
#include "LivingHost.hpp"

namespace win {
void DesktopLiving::pause(const Prefs &p, double t) {
    if (running) {
        layers.hide();
        frame.now = t;
        frame.paused = true;
        scene.step(p, frame);
    }
    running = false;
    frame.windows.clear();
    press = {};
    pointerScreen = -1;
    surveyAt = -1;
}
bool DesktopLiving::step(const Prefs &p, const CatRef &cat, const vector<Display> &displays,
                         const std::set<int> &blocked, const ScreenMap &survey,
                         const LivingScene::Follower &lead, Sample sample) {
    const auto stop = [&] {
        pause(p, sample.time);
        return false;
    };
    if (!p.living.enabled || !p.enabled || p.pointerTheme.enabled || !cat ||
        (sample.real && (GetForegroundWindow() != sample.foreground || pointerConfined())))
        return stop();
    auto skip = blocked;
    for (const auto &row : survey.full)
        if (!ScreenMap::browser(row.exe) && !survey.paused.contains(row.screen))
            skip.insert(row.screen);
    for (int i = SCLiveScreenLimit; i < int(displays.size()); ++i)
        skip.insert(i);
    std::erase_if(skip, [&](int i) { return i < 0 || i >= int(displays.size()); });
    frame.screens = {};
    for (int i = 0; i < int(displays.size()); ++i)
        frame.add(displays[i].open, i, displays[i].scale, skip.contains(i));
    const int here = frame.screens.displayAt(sample.pointer);
    if (here < 0 || frame.screens.displayAt(lead.output.anchor) < 0)
        return stop();
    if (skip != omitted) {
        pause(p, sample.time);
        scene.reset();
        omitted = std::move(skip);
    }
    const int index = frame.screens.indices[here];
    if (index != pointerScreen || front != sample.foreground) {
        press = {};
        pointerScreen = index;
        front = sample.foreground;
        surveyAt = -1;
    }
    frame.now = sample.time;
    frame.size = p.size;
    frame.defaultDisplay = index;
    frame.pointer = sample.pointer;
    frame.reduced = sample.reduced;
    frame.paused = false;
    const int selected = p.living.button;
    unsigned raw = sample.buttons;
    if (sample.real && (selected == 4 || selected == 5)) {
        if (GetAsyncKeyState(selected == 4 ? VK_XBUTTON1 : VK_XBUTTON2) & 0x8000)
            raw |= 1u << (selected - 1);
    }
    frame.touch = press.update(raw, selected, true);
    frame.allowPointerPlay = p.living.pointerPlay && !sample.reduced && !sample.suppressPlay && !raw;
    if (sample.real && frame.allowPointerPlay &&
        ((GetAsyncKeyState(VK_XBUTTON1) | GetAsyncKeyState(VK_XBUTTON2)) & 0x8000))
        frame.allowPointerPlay = false;
    bool moving = false;
    if (sample.real && p.living.windows)
        scanLedges(frame, displays, omitted, front, sample.time, surveyAt, moving);
    else {
        frame.windows.clear();
        surveyAt = -1;
    }
    running = true;
    const auto requested = scene.step(p, frame, cat, &lead);
    if (!scene.visible(0) || frame.screens.displayAt(scene.pose(0).anchor) < 0)
        return stop();
    delay = liveDelay(moving || scene.moving() || frame.touch.held, frame.reduced,
                      sample.onBattery, moving ? 0 : requested);
    return true;
}
bool DesktopLiving::show(Stage &stage, const vector<Display> &displays) {
    return running && layers.show(scene, frame, displays, omitted, nullptr, false, &stage);
}
} // namespace win
