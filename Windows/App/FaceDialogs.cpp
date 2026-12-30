#include "FaceDesk.hpp"
#include "CreatorRoom.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"
#include <cwctype>

namespace win {
using namespace workshop;
namespace {
wstring lowerName(wstring text) {
    for (auto &c : text) c = wchar_t(std::towlower(c));
    return text;
}
wstring featureName(int i) {
    return i == FaceArt::Eyes ? L"Eyes" : i == FaceArt::Nose ? L"Nose" : L"Mouth";
}
void doneControl(Ui &u, Box content) {
    const auto width = u.widthOf(Press::strong(36), L"Done");
    u.describe(id("done"), {content.right() - width, content.y - 46, width, 36}, L"Done");
}
} // namespace

void FaceDesk::closePalette(Ui &u) {
    room.book.end();
    room.open(u, largeInk ? CreatorRoom::Menu::FacePad : CreatorRoom::Menu::None);
}
void FaceDesk::dialog(Ui &u, Box all) {
    // The Windows caption buttons stay hit-testable above the sheet.
    all.y += Pages::buttonHigh;
    all.h -= Pages::buttonHigh;
    if (room.menu == CreatorRoom::Menu::FaceMove) options(u, all);
    else if (room.menu == CreatorRoom::Menu::FacePad) enlarged(u, all);
    else reset(u, all);
}
void FaceDesk::reset(Ui &u, Box all) {
    bool showing = true;
    const auto b = u.card(L"Reset this feature?", all, 431, 207, showing, false);
    u.paragraph(L"Restore the original " + lowerName(featureName(seq.channel())) +
                    L" and remove the custom color and drawings for this feature. Other features stay as they are.",
                row(b, b.y, b.h - 42), {14, 560}, u.look.soft());
    const Box footer = row(b, b.bottom() - 35, 35);
    if (button(u, id("face reset no"), column(footer, 0, 2), L"Keep editing")) showing = false;
    if (button(u, id("face reset yes"), column(footer, 1, 2), L"Reset feature", Icon::Undo, true)) {
        room.book.begin();
        seq.reset();
        if (seq.channel() == FaceArt::Eyes) {
            auto design = room.book.design();
            design.detail.eyeL = design.detail.eyeR = design.detail.pupil = 0;
            room.book.change(std::move(design));
        }
        room.book.end();
        showing = false;
    }
    if (!showing) room.open(u, CreatorRoom::Menu::None);
}
void FaceDesk::options(Ui &u, Box all) {
    bool showing = true;
    const auto area = u.card(L"Animate " + lowerName(featureName(seq.channel())), all, 650, std::min(545., all.h - 26), showing, true);
    doneControl(u, area);
    const Box field = row(area, area.y, 36);
    u.describe(id("face action search"), field, L"Search actions", Ui::Role::Edit);
    const auto typed = u.field(id("face action search"), field, search, L"Search actions", {14.5, 610}, 48, true);
    if (typed.changed) u.jump(id("face actions list"), 0);
    int picked = -99;
    const auto draw = [&](int key, Box at) {
        const auto n = std::count_if(seq.frames().begin(), seq.frames().end(), [&](const auto &f) { return f.track == key; });
        const auto name = title(key) + (n ? L" · " + std::to_wstring(n) : L"");
        if (button(u, id("face choose track", key + 5), at, name, Icon::None, seq.track() == key)) picked = key;
    };
    label(u, row(area, field.bottom() + 9, 24), L"Expressions", 14, 810);
    const Box moods = row(area, field.bottom() + 36, 34);
    for (int i = 0; i < 5; ++i) draw(-1 - i, column(moods, i, 5, 5));
    const auto needle = lowerName(search);
    vector<int> options;
    for (int n = 0; n < SCClipCount; ++n)
        if (needle.empty() || lowerName(title(n)).find(needle) != wstring::npos ||
            lowerName(wide(sc_clip(n).key)).find(needle) != wstring::npos)
            options.push_back(n);
    const auto position = moods.bottom() + 10;
    label(u, row(area, position, 24), L"Pet actions", 14, 810);
    hint(u, {area.right() - 280, position, 280, 24}, L"Numbers show how many frames you drew.", Side::Right);
    const Box viewport = row(area, position + 31, area.bottom() - position - 31);
    if (options.empty()) hint(u, row(viewport, viewport.y + 18, 32), L"No action has that name.", Side::Middle);
    MakerList list(u, id("face actions list"), lastOption, viewport, 10 + 40. * ((options.size() + 2) / 3));
    const auto grid = list.content();
    for (int i = 0; i < int(options.size()); ++i)
        draw(options[i], column(row(grid, grid.y + (i / 3) * 40., 34), i % 3, 3));
    list.end();
    if (typed.done && !options.empty()) picked = options.front();
    if (picked != -99) {
        track(u, picked);
        showing = false;
    }
    if (!showing) room.open(u, CreatorRoom::Menu::None);
}
void FaceDesk::enlarged(Ui &u, Box all) {
    if (u.take('Y', true) || (u.in.shift && u.take('Z', true))) room.history(u, true);
    if (u.take('Z', true)) room.history(u, false);
    bool showing = seq.kind() == -1 && seq.current();
    if (showing) {
        const auto titleText = featureName(seq.channel()) + L" · " + title(seq.track()) +
                               L" · " + std::to_wstring(seq.position() + 1) + L" / " + std::to_wstring(seq.indices().size());
        const auto b = u.card(titleText, all, std::min(850., all.w - 28), std::min(660., all.h - 24), showing);
        doneControl(u, b);
        if (button(u, id("ink big undo"), {b.x, b.y, 33, 33}, L"", Icon::Undo, false, room.book.canUndo(), L"Undo"))
            room.history(u, false);
        if (button(u, id("ink big redo"), {b.x + 38, b.y, 33, 33}, L"", Icon::Redo, false, room.book.canRedo(), L"Redo"))
            room.history(u, true);
        if (button(u, id("ink paper", 1), {b.right() - 117, b.y, 117, 33}, light ? L"Dark paper" : L"Light paper")) {
            light = !light;
            u.again();
        }
        if (seq.kind() == -1 && seq.current()) {
            if (seq.indices().size() > 1) strip(u, {b.x + 83, b.y, b.w - 216, 33});
            else hint(u, {b.x + 85, b.y, b.w - 214, 33}, L"Drag to draw  ·  Ctrl+Z to undo", Side::Middle);
            const auto dim = FaceArt::dimensions[seq.channel()];
            const bool beside = b.h < 510 && seq.channel() != FaceArt::Eyes;
            const double padWidth = beside ? b.w - 291 : b.w, padHeight = b.h - (beside ? 68 : 174);
            const double h = std::min(padHeight, padWidth * dim.high / dim.wide);
            const double w = h * dim.wide / dim.high;
            pad(u, {b.x + (padWidth - w) * .5, b.y + 43 + (padHeight - h) * .5, w, h}, true);
            if (beside) {
                const Box tools{b.right() - 271, b.y + 48, 271, 145};
                label(u, row(tools, tools.y, 29), L"Drawing tools", 16, 820);
                pens(u, tools.moved(0, 37), true);
                const auto *frame = seq.current();
                if (frame) {
                    int ticks = frame->ticks;
                    if (slider(u, id("ink duration", 1), row(tools, tools.y + 180), L"Duration", ticks, 1, 100)) {
                        if (u.in.held) room.book.begin();
                        seq.duration(ticks);
                        u.again();
                    }
                    hint(u, row(tools, tools.y + 220, 23), std::to_wstring(seq.current()->lines().size()) +
                         L" strokes  ·  " + std::to_wstring(seq.current()->points()) + L" points");
                    if (button(u, id("ink clear", 1), row(tools, tools.y + 250), L"Clear drawing", Icon::Undo, false,
                               !seq.current()->lines().empty())) seq.clear();
                }
            } else {
                const double tools = std::min(b.w, 614.);
                pens(u, {b.middle().x - tools / 2, b.bottom() - 113, tools, 113}, true);
            }
            if (room.noticeUntil > u.now && !room.message.empty())
                hint(u, {b.x, b.bottom() - (beside ? 20 : 134), b.w, 18}, room.message, Side::Middle);
        } else showing = false;
    }
    if (!showing) {
        history();
        largeInk = false;
        room.open(u, CreatorRoom::Menu::None);
    }
}
} // namespace win
