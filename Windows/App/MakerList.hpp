#pragma once
#include "Ui.hpp"

namespace win {
// One continuous editor with a draggable thumb. Tab still visits every
// control, but a clipped control is never advertised over another panel.
class MakerList {
    Ui &ui;
    const Id key;
    Id &last;
    const size_t first;
    const double length;
    Box viewport;
    double down;

  public:
    MakerList(Ui &u, Id list, Id &focused, Box frame, double total)
        : ui(u), key(list), last(focused), first(u.controls.size()), length(total), viewport(frame) {
        if (ui.enabled && !ui.caret()) {
            if (ui.take(VK_HOME))
                show(0);
            if (ui.take(VK_END))
                show(length);
        }
        down = ui.scroll(key, frame, total);
        if (ui.enabled && !ui.caret()) {
            if (ui.take(VK_PRIOR))
                show(down - frame.h + 35);
            if (ui.take(VK_NEXT))
                show(down + frame.h - 35);
        }
        ui.clip(frame);
    }
    Box content() const { return {viewport.x + 3, viewport.y - down + 4, viewport.w - 17, length - 8}; }
    bool visible(const Box &r) const { return r.bottom() > viewport.y && r.y < viewport.bottom(); }
    void show(double y) {
        const double to = std::clamp(y, 0., std::max(0., length - viewport.h));
        ui.reveal(key, to, to + viewport.h, viewport.h, true);
        ui.again();
    }
    void end() {
        ui.unclip();
        // A newly opened modal may have discarded the underlying controls.
        if (ui.controls.size() < first) return;
        Id chosen = 0;
        auto start = ui.controls.begin() + first;
        for (auto it = start; it != ui.controls.end(); ++it) {
            if (ui.focus(it->group)) {
                chosen = it->group;
                if (last != chosen &&
                    (it->box.y < viewport.y + 3 || it->box.bottom() > viewport.bottom() - 3)) {
                    ui.reveal(key, it->box.y + down - viewport.y - 6,
                              it->box.bottom() + down - viewport.y + 6, viewport.h);
                    ui.again();
                }
            }
            it->box = it->box.shared(viewport);
        }
        last = chosen;
        ui.controls.erase(
            std::remove_if(start, ui.controls.end(),
                           [](const Ui::Control &c) { return c.box.h < 4 || c.box.w < 4; }),
            ui.controls.end());
        if (length <= viewport.h)
            return;
        const Id handle = key ^ id("maker thumb");
        const Box rail{viewport.right() - 12, viewport.y, 12, viewport.h};
        const double height = std::clamp(viewport.h * viewport.h / length, 27., viewport.h);
        const double y = rail.y + (rail.h - height) * down / (length - rail.h);
        ui.hit(handle, rail, false);
        const bool lit = ui.over(rail) || ui.isDown(handle);
        if (ui.isDown(handle))
            show((ui.in.at.y - rail.y - height * .5) / (rail.h - height) * (length - rail.h));
        ui.fill({rail.x + 5, rail.y, 3, rail.h}, ui.look.ink(.08), 1.5);
        ui.fill({rail.x + 3, y, 7, height}, ui.look.ink(lit ? .56 : .29), 3.5);
    }
};

inline bool makerTitle(Ui &ui, Id key, Box b, const wstring &name, bool on) {
    ui.words(name, {b.x, b.y, b.w - 81, b.h}, {17, 850}, ui.look.ink());
    const Box reset{b.right() - 72, b.y, 72, b.h};
    const bool enabled = ui.enabled;
    ui.enabled &= on;
    ui.describe(key, reset, L"Reset " + name);
    const bool doIt = ui.press(key, reset, {Press::Bare, b.h, 4, 12.5, 700}, L"Reset", Icon::Undo);
    ui.enabled = enabled;
    return doIt;
}
} // namespace win
