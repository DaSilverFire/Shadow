#include "Pages.hpp"
#include "MovePad.hpp"
#include "PictureCorners.hpp"

namespace win {
void Pages::openMoves() {
    if (draft || browsing || booth)
        return;
    turn(Page::Settings);
    topic = 1;
    movePad = std::make_shared<MovePad>();
    ui.forget();
    ui.again();
}

void Pages::stopMoves() {
    if (!movePad)
        return;
    movePad->cancel();
    if (ui.isDown(id("move pad")))
        ui.forget();
}

void Pages::moveSettings() {
    static constexpr const wchar_t *labels[]{L"Hang on", L"Belly slide", L"Low tug", L"Two paws",
                                             L"Fast roll"};
    constexpr int choices = int(std::size(labels));
    static_assert(SCDragHangOn == 0 && SCDragBellySlide == 1 && SCDragLowTug == 2 &&
                  SCDragTwoPaws == 3 && choices == MovePad::roll + 1);
    auto &practice = *movePad;
    const bool panel = where == Where::Panel;
    const double width = std::min(904., all.w - (panel ? 36 : 56));
    const Box bar{(all.w - width) * .5, head + 5., width, 36};
    const Box done{bar.right() - 80, bar.y, 80, 36};
    ui.words(L"Try moves", {bar.x, bar.y, width - 86, bar.h}, {panel ? 21. : 25., 850}, ui.look.ink());
    ui.describe(id("moves done"), done, L"Done");
    if (ui.press(id("moves done"), done, Press::strong(36), L"Done") || ui.take(VK_ESCAPE)) {
        movePad.reset();
        ui.forget();
        ui.focusKey(id("try moves"));
        return;
    }
    const auto guide =
        L"Drag in the room to try each grip. Keep scrolling to roll faster, then stop to see a stumble.";
    const Type note{panel ? 14. : 15., 550};
    const Box hint{bar.x, bar.bottom() + 7, width, std::ceil(ui.high(guide, note, width)) + 1};
    ui.paragraph(guide, hint, note, ui.look.soft());
    constexpr double height = 36, gap = 7;
    const int columns = panel ? 3 : choices;
    const double grid = all.h - (panel ? foot + 10 + height + gap : 23) - height;
    const double top = hint.bottom() + 11;
    const Box b{bar.x, top, width, grid - 42 - top};
    const Box row{b.x, b.bottom(), b.w, grid - b.bottom()};
    const bool ready = prefs.enabled && current;
    const auto key = id("move pad");
    const bool night = ui.look.dark != prefs.playInverted;
    if (!studio.rooms.view(ui, b, prefs.playScene, night))
        ui.fill(b, ui.look.room());
    if (ready) {
        gripArea = b;
        ui.hit(key, b, false);
        const bool down = ui.isDown(key);
        // A wheel event supplies its own client point. It can arrive before
        // WM_MOUSEMOVE, for example when a window opens under the pointer.
        const bool wheelHere = ui.enabled && b.has(ui.in.at);
        const double wheel = wheelHere ? .4 * (ui.in.wheel != 0 ? ui.in.wheel : ui.in.across) : 0;
        practice.advance(current, now, b.w, b.h, k,
                         {{ui.in.at.x - b.x, ui.in.at.y - b.y},
                          down && (ui.in.pressed & SCPrimary),
                          down && (ui.in.held & SCPrimary),
                          wheel});
        const auto &out = practice.frame;
        if (practice.pose.boneCount > 0) {
            const RECT clip{LONG(std::lround(b.x * k)), LONG(std::lround(b.y * k)),
                            LONG(std::lround(b.right() * k)), LONG(std::lround(b.bottom() * k))};
            ui.lift();
            studio.draw(*current, practice.pose, *ui.page, b.x * k + out.anchor.x,
                        b.y * k + out.anchor.y, !current->paleLine, true, &clip);
            ui.lower();
            // Scripted motion has its own target. For real drags the window cursor stays visible.
            if (practice.demonstrating() || !b.has(ui.in.at)) {
                ui.clip(b);
                dotSample({b.x + out.hotspot.x / k, b.y + out.hotspot.y / k}, 1.);
                ui.unclip();
            }
        }
        ui.again(practice.demonstrating() || practice.dragging || wheel ? 0 : out.nextTick);
    } else {
        stopMoves();
        if (!prefs.enabled) {
            const Box resume = Box::around(b.middle(), 136, 42);
            ui.describe(id("resume moves"), resume, L"Resume");
            if (ui.press(id("resume moves"), resume, Press::strong(42), L"Resume", Icon::Play)) {
                prefs.enabled = true;
                changed();
            }
        }
    }
    pictureCorners(ui, b, 22, ui.look.page());
    ui.edge(b, ui.look.ink(.12), 1, 22);
    const int move = practice.playing;
    const auto caption = !prefs.enabled             ? L"Paused"
                         : !current                 ? L"Loading…"
                         : move == MovePad::dizzy   ? L"Dizzy!"
                         : move == MovePad::roll    ? L"Rolling"
                         : move >= 0                ? labels[move]
                         : practice.demonstrating() ? L"Playing"
                                                    : L"Ready";
    ui.words(L"Play a preview", row, {15, 750}, ui.look.ink());
    ui.words(caption, row, {14, 650}, ui.look.soft(), Side::Right);
    const bool enabled = ui.enabled;
    ui.enabled = enabled && ready;
    for (int index = 0; index < choices; ++index) {
        const bool second = index >= columns;
        const double cell = (width + 6.) / (second ? choices - columns : columns);
        const double x = bar.x + (index % columns) * cell;
        const Box button{x, grid + (second ? height + gap : 0.), cell - 6, height};
        const bool active = move == index || (move == MovePad::dizzy && index == MovePad::roll);
        const auto choice = id("move replay", index);
        ui.describe(choice, button, wstring(L"Play ") + labels[index]);
        const Press style{active ? Press::Strong : Press::Pale, height, 4, 14, 700};
        if (ui.press(choice, button, style, labels[index])) {
            practice.replay(index);
            ui.again();
        }
    }
    ui.enabled = enabled;
}
} // namespace win
