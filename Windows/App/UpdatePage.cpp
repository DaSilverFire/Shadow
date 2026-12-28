#include "Front.hpp"
#include <shobjidl.h>

namespace win {
#ifndef SHADOW_ROOM_PREVIEW
namespace {
wstring chooseUpdate(HWND owner) {
    Ref<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, dialog.any())))
        throw std::runtime_error("Couldn’t open the file picker.");
    const COMDLG_FILTERSPEC types[] = {{L"Shadow update and package", L"Shadow-Windows.json;Shadow-*-Windows-x64.zip"}};
    FILEOPENDIALOGOPTIONS options{};
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST |
                       FOS_DONTADDTORECENT | FOS_NODEREFERENCELINKS);
    dialog->SetTitle(L"Choose Shadow-Windows.json beside the Windows ZIP");
    dialog->SetFileTypes(1, types);
    dialog->SetOkButtonLabel(L"Check update");
    const HRESULT picked = dialog->Show(owner);
    if (picked == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return {};
    Ref<IShellItem> item;
    PWSTR filename = nullptr;
    if (FAILED(picked) || FAILED(dialog->GetResult(item.put())) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &filename)))
        throw std::runtime_error("Choose a local Shadow update.");
    wstring result(filename);
    CoTaskMemFree(filename);
    return result;
}
} // namespace

void Front::showUpdates(bool check) {
    if (!program.updates)
        return;
    if (busy || importing.valid() || (pages && pages->isCustomizing())) {
        if (isWindowOpen() && !busy)
            MessageBoxW(window.handle, L"Finish importing, saving or cancelling your pet first.", L"Shadow updates", MB_OK);
        return;
    }
    if (!open())
        return;
    pages->leave();
    pages->page = page = Page::Settings;
    pages->updatesOpen = true;
    if (check && !program.updates->view().badge() && !program.updates->view().busy())
        pendingUpdate = updates::Action::Check;
    window.due = 0;
}
void Front::updateTick() {
    using updates::Action;
    auto &manager = *program.updates;
    if (!pendingUpdate && !manager.view().busy() && manager.wait() > .05)
        return;
    const auto state = desktop->state();
    const HWND owner = panel.handle && IsWindowVisible(panel.handle) ? panel.handle : window.handle;
    const bool showing = owner && IsWindowVisible(owner) && !IsIconic(owner) && pages && pages->updatesOpen &&
                         pages->page == Page::Settings && GetForegroundWindow() == owner;
    const bool safe =
        PageTiming::quietForUpdate(state, importing.valid(), pages && pages->isCustomizing(), showing);
    const auto action = std::exchange(pendingUpdate, {});
    if (action && pages && pages->updatesOpen) {
        if (*action == Action::Notes) {
            busy = true;
            MessageBoxW(owner, manager.view().notes.c_str(), L"What’s new in Shadow", MB_OK | MB_ICONINFORMATION);
            busy = false;
        } else if (*action == Action::Local) {
            busy = true;
            try {
                const auto path = chooseUpdate(owner);
                if (!path.empty())
                    manager.perform(*action, path);
            } catch (const std::exception &e) {
                MessageBoxW(owner, wide(e.what()).c_str(), L"Shadow updates", MB_OK | MB_ICONINFORMATION);
            }
            busy = false;
        } else if (*action == Action::Install && (!safe || !showing)) {
            MessageBoxW(owner, L"Return to Shadow and finish any pet edits before restarting.", L"Shadow updates", MB_OK);
        } else
            manager.perform(*action);
    }
    bool quit = false;
    if (manager.tick(safe, showing, quit) || action)
        panel.due = window.due = 0;
    if (quit)
        program.quit();
}
#endif
void Pages::updateButton(const Box &b) {
    const auto status = house.updateView();
    Press style = Press::pill(12, 15);
    ui.describe(id("open updates"), b, L"Updates");
    style.on = status.badge();
    if (ui.press(id("open updates"), b, style, status.badge() ? L"Update" : L"Updates",
                 status.badge() ? Icon::Down : Icon::Redo,
                 house.preview ? L"About updates in the preview"
                               : L"Check for updates or use a local Windows release")) {
        updatesOpen = true;
        ui.forget();
        ui.again();
    }
}
void Pages::updatePage() {
    using namespace updates;
    const View v = house.updateView();
    const bool panel = where == Where::Panel;
    const double w = std::min(642., all.w - (panel ? 36 : 62)), left = (all.w - w) / 2;
    const double top = panel ? head + 5 : std::max(head + 8, (all.h - 338) / 2);
    ui.words(L"Updates", {left, top, w - 85, 36}, {panel ? 21. : 25., 800}, ui.look.ink());
    ui.describe(id("updates done"), {left + w - 72, top, 72, 36}, L"Done");
    if (ui.press(id("updates done"), {left + w - 72, top, 72, 36}, Press::strong(36), L"Done") || ui.take(VK_ESCAPE)) {
        updatesOpen = false;
        ui.forget();
        ui.again();
        return;
    }
    const Box box{left, top + (panel ? 46 : 50), w, panel ? 263. : 206.};
    ui.fill(box, ui.look.pale(), panel ? 20 : 24);
    const auto x = left + (panel ? 16 : 24);
    const double width = w - 2 * (x - left), first = box.y + (panel ? 15 : 19);
    const Spot at{x + 25, first + 25};
    ui.disc(at, 25, ui.look.moon());
    if (const auto &art = face(prefs.cat))
        ui.place(art, {at.x, at.y + 4}, 42. / art.w);
    else
        ui.icon(Icon::Paw, at, 26, ui.look.ink());
    const wstring installed = L"Version " + wide(version) + L"  ·  Build " + std::to_wstring(build);
    ui.words(L"Shadow for Windows", {x + 64, first, width - 64, 25}, {18, 800}, ui.look.ink());
    ui.words(installed, {x + 64, first + 26, width - 64, 20}, {14, 600}, ui.look.soft());
    if (house.preview) {
        const wstring text = L"This preview uses a separate profile. Your installed copy manages the "
                             L"desktop cursor and software updates.";
        ui.paragraph(text, {x, first + 68, width, panel ? 130. : 92.}, {15, 650}, ui.look.ink());
        return;
    }
    const bool progress = v.phase == Phase::Downloading;
    if (!panel && v.bytes)
        ui.words(number(std::round(v.bytes / 1e6)) + L" MB", {x, first, width, 28}, {15, 700}, ui.look.ink(), Side::Right);
    const double messageY = first + (panel ? 62 : 61);
    wstring message = v.message.empty() ? L"Check for a new release or choose a verified update from your computer." : v.message;
    if (v.offline && v.phase == Phase::Available)
        message = L"Shadow " + v.latest + L" is available from this file.";
    const double messageWidth = width - (progress ? 52 : 0);
    ui.paragraph(message, {x, messageY, messageWidth, panel ? 59. : 47.}, {panel ? 14. : 15., 700}, ui.look.ink());
    if (progress) {
        ui.words(std::to_wstring(v.progress) + L"%", {x, messageY, width, 22}, {15, 800}, ui.look.ink(), Side::Right);
        const double bar = messageY + (panel ? 44 : 28);
        ui.fill({x, bar, width, 7}, ui.look.groove(), 4);
        if (v.progress > 0)
            ui.fill({x, bar, width * v.progress / 100., 7}, ui.look.strong(), 4);
    }
    const double line = box.bottom() - (panel ? 92 : 61), gap = 9, bh = panel ? 36 : 40;
    const double primary = panel ? width : width * .5;
    const Box main{x, line, primary, bh}, second{panel ? x : x + primary + gap, panel ? line + bh + 7 : line,
                                               panel ? width : width - primary - gap, bh};
    const auto button = [&](const Box &b, Action action, const wstring &title, bool strong, const wstring &hint = {}) {
        auto style = strong ? Press::strong(bh) : Press::pale(bh);
        style.size = panel ? 14.5 : 15.5;
        ui.describe(id("update action", int(action)), b, title);
        if (ui.press(id("update action", int(action)), b, style, title, Icon::None, hint)) {
            house.update(action);
            ui.again();
        }
    };
    if (v.busy()) {
        button(main, Action::Cancel, L"Cancel", false);
    } else if (v.badge()) {
        const bool ready = v.phase == Phase::Ready;
        const wstring size = panel ? L" · " + number(std::round(v.bytes / 1e6)) + L" MB" : L"";
        button(main, ready ? Action::Install : Action::Download,
               ready ? L"Restart and install " + v.latest : (v.offline ? L"Verify package" : L"Download " + v.latest) + size, true);
        button(second, Action::Cancel, L"Not now", false);
    } else {
        const bool manual = v.phase == Phase::Manual;
        button(main, manual ? Action::Releases : Action::Check, manual ? L"View releases" : L"Check for updates", true);
        button(second, Action::Local, L"Update from file…", false, L"Choose Shadow-Windows.json beside the ZIP");
    }
    if (v.badge() && !v.notes.empty()) {
        const Box notes{x, messageY + (panel ? 39 : 23), width, line - messageY - (panel ? 42 : 24)};
        if (ui.high(v.notes, {13, 600}, notes.w) <= notes.h) {
            ui.paragraph(v.notes, notes, {13, 600}, ui.look.soft());
        } else if (ui.press(id("release notes"), {notes.x, notes.y, 120, 24}, Press::bare(24, 13, false), L"What’s new…")) {
            house.update(Action::Notes);
            ui.again();
        }
    }
    const double below = box.bottom() + (panel ? 24 : 29);
    bool daily = v.daily;
    if (ui.toggle(id("daily updates"), {left + 2, below}, L"Check daily", {15, 800}, daily))
        house.update(Action::Daily);
    ui.words(v.checked.empty() || v.checked == L"Never" ? L"Never checked" : L"Last check  " + v.checked,
             {left + 137, below - 13, w - 139, 26}, {panel ? 12. : 14., 600}, ui.look.soft(), Side::Right);
    ui.paragraph(L"Daily checks look on GitHub when Shadow is open and your connection is unmetered. You choose when to download and restart.",
                 {left + 2, below + 21, w - 4, 89}, {panel ? 13.5 : 14.5, 600}, ui.look.soft());
}
} // namespace win
