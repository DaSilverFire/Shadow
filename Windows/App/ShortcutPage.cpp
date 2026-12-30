#include "Pages.hpp"
#include "Visibility.hpp"

namespace win {
class ShortcutPage {
  public:
    int editing = -1, tab = 0;
    keys::Binding draft;
    wstring issue;
};

void Pages::openKeys() {
    if (draft || browsing || booth) return;
    turn(Page::Settings);
    topic = 3;
    soundsPage.reset();
    keyPage = std::make_shared<ShortcutPage>();
    ui.forget();
    ui.again();
}
void Pages::keySettings() {
    auto &state = *keyPage;
    auto &keys = keys::bindings();
    const bool panel = where == Where::Panel;
    const auto outer = ui.look;
    const double width = std::min(700., all.w - (panel ? 36 : 56));
    const Box top{(all.w - width) * .5, head + (panel ? 5. : 10.), width, 36};
    const Box done{top.right() - 88, top.y, 88, 36};
    const bool editingKey = state.editing >= 0;
    const auto back = editingKey ? L"Cancel" : L"Done";
    ui.words(!editingKey ? L"Pet shortcuts" : state.editing ? L"Second shortcut" : L"First shortcut",
             {top.x, top.y, width - 94, 36}, {panel ? 21. : 25., 850}, outer.ink());
    ui.describe(id("keys done"), done, back);
    if (ui.press(id("keys done"), done, Press::strong(36), back) || ui.take(VK_ESCAPE)) {
        ui.forget();
        if (editingKey) {
            ui.focusKey(id("change key", state.editing));
            state.editing = -1;
            state.issue.clear();
        } else {
            keyPage.reset();
            ui.focusKey(id("visibility shortcuts"));
        }
        ui.again();
        return;
    }
    const double y = top.bottom() + 12;
    const Box panelBox{top.x, y, width, std::min(424., all.h - y - (panel ? foot + 10 : 24))};
    ui.fill(panelBox, outer.card(), 22);
    ui.look = outer.onCard();
    const auto area = panelBox.in(panel ? 14 : 20, 15);
    const auto button = [&](Id buttonId, const Box &b, const wstring &title, bool chosen, bool main = false) {
        ui.describe(buttonId, b, title, main ? Ui::Role::Button : Ui::Role::Check, chosen);
        return ui.press(buttonId, b, {(main || chosen) ? Press::Strong : Press::Pale, b.h, 6, 14.5, 750},
                        title);
    };
    const auto line = [&](const wstring &text, const Box &b, double size, bool heavy = false) {
        ui.words(text, b, ui.fitted(text, {size, heavy ? 800 : 650}, b.w, .74),
                 heavy ? ui.look.ink() : ui.look.soft(), Side::Middle);
    };
    if (!editingKey) {
        line(L"Show or hide all desktop pets", {area.x, area.y, area.w, 28}, 18, true);
        line(L"Hiding them also restores the system pointer.", {area.x, area.y + 29, area.w, 23}, 14);
        const double pitch = std::min(63., (area.h - 206) / 2);
        for (int i : {0, 1}) {
            const auto binding = keys.get(i);
            const double row = area.y + 59 + i * pitch;
            const Box edit{area.right() - 62, row, 62, 35};
            const Box name{area.x, row, panel ? 91. : 162., 35};
            const Box text{name.right(), row, edit.x - name.right() - 5, 35};
            ui.words(i ? L"Second" : L"First", name, {15, 750}, ui.look.ink());
            const auto title = binding.name();
            line(title, text, 16, true);
            ui.describe(id("change key", i), edit, (i ? L"Change second shortcut " : L"Change first shortcut ") + title);
            if (ui.press(id("change key", i), edit, Press::pill(), L"Edit")) {
                state.editing = i;
                state.draft = binding.key ? binding : keys::defaults[i];
                state.tab = state.draft.key >= VK_F1 ? 0 : state.draft.key >= 'A' ? 1 : 2;
                state.issue.clear();
                ui.forget();
                ui.again();
            }
            if (keys.busy(i))
                line(L"In use or reserved. Edit to retry.", {area.x, row + 35, area.w, 17}, 12.5, true);
        }
        const double sy = area.y + 60 + 2 * pitch;
        const auto note = house.preview && !keys.armed()
            ? L"Keys activate when this preview owns the desktop."
            : L"Either shortcut works while Shadow is running.";
        line(note, {area.x, sy, area.w, 22}, 13.5);
        ui.fill({area.x, sy + 31, area.w, 1}, ui.look.ink(.12));
        line(L"Macro keyboard", {area.x, sy + 42, area.w, 23}, 15.5, true);
        line(L"Run the app with one of these arguments.", {area.x, sy + 66, area.w, 20}, 13.5);
        const wchar_t *const options[] = {L"--hide-pet", L"--show-pet", L"--toggle-pet"};
        for (int j : {0, 1, 2}) {
            const double w = (area.w - 10) / 3;
            const Box cell{area.x + j * (w + 5), sy + 92, w, 27};
            ui.fill(cell, ui.look.pale(), 9);
            line(options[j], cell, 13.5, true);
        }
        line(L"These commands leave a closed app closed.", {area.x, sy + 124, area.w, 20}, 13.);
    } else {
        auto &value = state.draft;
        const auto clear = [&] { state.issue.clear(); ui.again(); };
        const Box name{area.x, area.y, area.w, 29};
        line(value.name(), name, 20, true);
        const double w = (area.w - 18) / 4;
        const UINT mods[] = {MOD_CONTROL, MOD_ALT, MOD_SHIFT, MOD_WIN};
        const wchar_t *const labels[] = {L"Ctrl", L"Alt", L"Shift", L"Win"};
        for (int j : {0, 1, 2, 3}) {
            if (button(id("key modifier", j), {area.x + j * (w + 6), name.bottom() + 7, w, 33}, labels[j],
                       (value.mods & mods[j]) != 0)) {
                value.mods ^= mods[j];
                clear();
            }
        }
        const Box tabs{area.x, name.bottom() + 48, area.w, 35};
        state.tab = ui.segments(id("key group"), tabs, {L"F-keys", L"Letters", L"Numbers"}, state.tab);
        const double bottom = area.bottom() - 37;
        const int count = state.tab == 0 ? 24 : state.tab == 1 ? 26 : 10;
        const int columns = state.tab == 2 ? 5 : panel ? 7 : 9;
        const int lines = (count + columns - 1) / columns;
        const double rowH = std::min(45., (bottom - tabs.bottom() - 54) / lines);
        const double ww = (area.w + 4) / columns;
        for (int i = 0; i < count; ++i) {
            const Box b{area.x + (i % columns) * ww, tabs.bottom() + 8 + (i / columns) * rowH, ww - 4, rowH - 4};
            const UINT code = (state.tab == 0 ? VK_F1 : state.tab == 1 ? 'A' : '0') + i;
            if (button(id("key letter", code), b, keys::Binding{code, 0}.name(), value.key == code)) {
                value.key = code;
                clear();
            }
        }
        const bool duplicate = value.key && value == keys.get(1 - state.editing);
        const auto note = !state.issue.empty() ? state.issue
                        : duplicate ? L"Choose a different shortcut for each button."
                        : !value.valid() ? L"Add a modifier for letters and digits."
                        : value.key == VK_F12 ? L"Windows may reserve F12 for debugging."
                        : L"Choose a key and any modifiers.";
        line(note, {area.x, bottom - 38, area.w, 31}, 13.5);
        const double cell = (area.w - 12) / 3;
        bool off = button(id("key off"), {area.x, bottom, cell, 37}, L"Turn off", false);
        if (button(id("key default"), {area.x + cell + 6, bottom, cell, 37}, L"Default", false)) {
            value = keys::defaults[state.editing];
            state.tab = state.editing;
            clear();
        }
        ui.enabled = value.valid() && !duplicate;
        bool save = button(id("key save"), {area.right() - cell, bottom, cell, 37}, L"Save", false, true);
        ui.enabled = true;
        if (off || save) {
            const auto result = keys.set(state.editing, off ? keys::Binding{} : value);
            if (result == keys::Result::Ok) {
                ui.forget();
                ui.focusKey(id("change key", state.editing));
                state.editing = -1;
            } else if (result == keys::Result::Conflict)
                state.issue = L"In use or reserved. Try a different shortcut.";
            else
                state.issue = L"Couldn’t save this shortcut.";
            ui.again();
        }
    }
    ui.look = outer;
}
} // namespace win
