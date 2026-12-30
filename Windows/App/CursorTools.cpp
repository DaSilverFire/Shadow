#include "Pages.hpp"

namespace win {
namespace {
constexpr Arrow marks[]{Arrow::Dot,     Arrow::Link,        Arrow::Grab,  Arrow::Grabbing,
                        Arrow::Working, Arrow::Precision,   Arrow::Cell,  Arrow::ZoomIn,
                        Arrow::ZoomOut, Arrow::Help,        Arrow::Copy,  Arrow::Alias,
                        Arrow::Menu,    Arrow::Unavailable, Arrow::Remove};
constexpr const wchar_t *labels[]{L"Dot",     L"Link",  L"Grab",    L"Grabbing", L"Busy",
                                  L"Precise", L"Cell",  L"Zoom in", L"Zoom out", L"Help",
                                  L"Copy",    L"Alias", L"Menu",    L"Blocked",  L"Remove"};
} // namespace

// Window-local only. A drag that started on the tray of toys stays a
// closed paw over the room until the button comes back up.
Arrow Pages::toolAt(Spot point, bool held) const {
    if (!prefs.enabled || help || programs || choosingFamily())
        return Arrow::None;
    if (page == Page::Settings && editing && cursorSheet == 4) {
        for (size_t i = 0; i < toolCells.size(); ++i)
            if (toolCells[i].has(point) && toolCells[i].w > 0)
                return held && marks[i] == Arrow::Grab ? Arrow::Grabbing : marks[i];
    }
    if (prefs.pointerTheme.enabled)
        return Arrow::None;
    if (page == Page::Settings && inMoves() && gripArea.w > 0 &&
        (gripArea.has(point) || (held && ui.isDown(id("move pad")))))
        return held ? Arrow::Grabbing : Arrow::Grab;
    if (page == Page::Play && shelfArea.w > 0 && !playVolume && !effectsOpen &&
        (shelfArea.has(point) || (held && dragged >= 0)))
        return held ? Arrow::Grabbing : Arrow::Grab;
    return Arrow::None;
}

// These can be tried without taking over any cursor outside Shadow.
void Pages::toolControls(const Box &b) {
    static_assert(std::size(marks) == std::size(labels) &&
                  std::size(marks) == std::tuple_size_v<decltype(tools)>);
    const auto &s = prefs.dot;
    if (s != toolStyle) {
        tools = {};
        toolStyle = s;
    }
    const double gap = 5, step = (b.w + gap) / 5, row = std::min(92., (b.h - 58) / 3);
    const bool curled = ui.isDown(id("cursor tool", 2));
    for (int i = 0; i < int(tools.size()); ++i) {
        const Box cell{b.x + step * (i % 5), b.y + row * (i / 5), step - gap, row - gap};
        toolCells[i] = cell;
        const int k = marks[i] == Arrow::Grab && curled ? i + 1 : i;
        auto &art = tools[k];
        if (!art) {
            constexpr int side = 144;
            auto pixels = toolPixels(side, 3., marks[k], s);
            for (size_t n = 0; n < pixels.size(); n += 4)
                for (int c = 0; c < 3; ++c)
                    pixels[n + c] = uint8_t((pixels[n + c] * pixels[n + 3] + 127) / 255);
            art = ui.art(pixels.data(), side, side, side * 4, 3, .5, .5);
        }
        const auto key = id("cursor tool", i);
        ui.describe(key, cell, labels[i]);
        ui.hit(key, cell);
        ui.fill(cell, ui.over(cell) ? ui.look.groove() : ui.look.pale(), 13);
        if (ui.focus(key))
            ui.focusRing(cell.in(2), 12, 1);
        ui.place(art, {cell.middle().x, cell.y + (cell.h - 19) * .5},
                 std::min(1.55, (cell.h - 23) / 36.));
        ui.words(labels[i], {cell.x + 2, cell.bottom() - 22, cell.w - 4, 18},
                 ui.fitted(labels[i], {13, 700}, cell.w - 5, .76), ui.look.ink(), Side::Middle);
    }
    ui.paragraph(
        L"Hover to try each tool. Hold Grab to curl the paw. Other apps may use their own pointer.",
        {b.x + 4, b.y + 3 * row + 6, b.w - 8, 50}, {13, 550}, ui.look.soft());
}
} // namespace win
