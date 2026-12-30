// Offscreen Windows renderer and local page event queue only.
#include "Pages.hpp"
#include "MovePad.hpp"
#include "PetFiles.hpp"
#include "Visibility.hpp"
#include "Stage.hpp"
#include <filesystem>
#include <cstdio>
#include <stdexcept>

using namespace win;
namespace {
namespace fs = std::filesystem;
int tests, frames, views;
void check(bool ok, const char *why) {
    ++tests;
    if (!ok)
        throw std::runtime_error(why);
}
void tryMoves(Studio &studio, const fs::path &root, int w, int h, double scale, bool dark) {
    const bool panel = w == 380;
    const auto dir = root / (std::to_wstring(w) + (dark ? L"-dark" : L"-light"));
    check(fs::create_directory(dir), "new output");
    const Size size{int(std::lround(w * scale)), int(std::lround(h * scale))};
    auto canvas = studio.canvas(size);
    check(canvas && canvas->page, "offscreen target");
    Prefs prefs;
    prefs.cat = panel ? L"Biscuit" : w == 862 ? L"Clover" : L"Shadow";
    prefs.modelDirectory = (dir / "Private").wstring();
    prefs.playScene = panel ? 1 : w == 862 ? 2 : w == 1060 ? 4 : 0;
    House house;
    house.preview = true;
    Pages pages(studio, prefs, house);
    auto &ui = pages.ui;
    ui.reduced = panel;
    double t = 2;
    const auto draw = [&] {
        pages.draw(*canvas, scale, t += .05, panel ? Where::Panel : Where::Window, dark);
        ++frames;
        check(pages.isFine(), "offscreen draw");
        check(!Voice::previewing() && !prefs.sound && !keys::bindings().armed() && !house.live,
              "isolation");
    };
    const auto image = [&](const wchar_t *name) {
        vector<uint8_t> rgba(size.wide * size.high * 4);
        check(studio.read(*canvas, size, rgba.data(), size.wide * 4), "read back");
        const auto bytes = encode(rgba.data(), size.wide, size.high);
        check(!bytes.empty(), "PNG");
        exchange::saveBytes((dir / (wstring(name) + L".png")).wstring(), bytes.data(), bytes.size(),
                            false);
        ++views;
    };
    const auto control = [&](Id key) {
        for (const auto &v : ui.controls) {
            if (v.key != key)
                continue;
            const auto &b = v.box;
            check(b.x >= -.1 && b.right() <= w + .51 && b.y >= -.1 &&
                      b.bottom() <= h - (panel ? Pages::foot : 0) + .51,
                  "control outside content");
            return v;
        }
        throw std::runtime_error("missing control");
    };
    const auto tap = [&](Id key) {
        const auto hit = control(key);
        check(hit.enabled, "button disabled");
        ui.feed({Event::Down, hit.box.middle(), SCPrimary});
        ui.feed({Event::Up, hit.box.middle(), SCPrimary});
        draw();
        draw();
        draw();
    };
    const auto key = [&](UINT k) {
        Event input{Event::Key};
        input.key = k;
        ui.feed(input);
        draw();
        draw();
    };
    pages.turn(Page::Settings);
    pages.topic = 1;
    draw();
    draw();
    const Box link = control(id("try moves")).box;
    check(control(id("dot")).box.bottom() <= link.y + .1 &&
              link.bottom() <= control(id("open edge")).box.y + .1,
          "Cursor link order");
    image(L"01-Cursor");
    tap(id("try moves"));
    check(pages.inMoves() && pages.movePad->pose.boneCount, "open practice");
    static constexpr const wchar_t *names[]{L"Play Hang on", L"Play Belly slide", L"Play Low tug",
                                            L"Play Two paws", L"Play Fast roll"};
    static_assert(std::size(names) == MovePad::roll + 1);
    const double inset = panel ? 18. : std::max(28., (w - 904.) / 2);
    for (int i = 0; i <= MovePad::roll; ++i) {
        const auto item = control(id("move replay", i));
        check(item.name == names[i] && ui.wide(item.name.substr(5), {14, 700}) + 8 <= item.box.w,
              "button label clipped");
        if (i == 0 || (panel && i == 3))
            check(std::abs(item.box.x - inset) < .6, "preview row left inset");
        if (i == MovePad::roll || (panel && i == 2))
            check(std::abs(item.box.right() - (w - inset)) < .6, "preview row right inset");
        for (int j = i + 1; j <= MovePad::roll; ++j) {
            const auto other = control(id("move replay", j));
            const auto overlap = item.box.shared(other.box);
            check(overlap.w <= 0 || overlap.h <= 0, "button overlap");
        }
    }
    image(L"02-Ready");
    const Spot p{w * .39, h * .49};
    const auto drag = [&](int i) {
        check(pages.toolAt(p, false) == Arrow::Grab, "moves pad offers the open paw");
        ui.feed({Event::Down, p, SCPrimary});
        draw();
        check(pages.toolAt(p, true) == Arrow::Grabbing, "moves pad curls on a stationary press");
        check(!pages.movePad->demonstrating() && pages.movePad->dragging, "manual takeover");
        for (int n = 1; n <= 10; ++n) {
            ui.feed({Event::Move, {p.x + n * 6, p.y + n}});
            draw();
        }
        check(pages.movePad->playing == i, "live grip");
    };
    for (const auto i : {0, 1, 2, 3, 0}) {
        drag(i);
        if (i == 1)
            image(L"03-Drag");
        ui.feed({Event::Move, {w + 30., h + 40.}});
        draw();
        check(pages.movePad->dragging && pages.movePad->frame.hotspot.x < w * scale, "captured outside");
        check(pages.toolAt({w + 30., h + 40.}, true) == Arrow::Grabbing, "captured grip stays curled");
        ui.feed({Event::Up, {w + 30., h + 40.}, SCPrimary});
        draw();
        check(!pages.movePad->dragging && pages.movePad->playing == -1, "released outside");
        check(pages.toolAt({w + 30., h + 40.}, false) == Arrow::None &&
                  pages.toolAt(p, false) == Arrow::Grab,
              "release restores the original role");
    }
    tap(id("move replay", 3));
    for (int n = 0; n < 20; ++n)
        draw();
    check(pages.movePad->playing == 3, "play selected grip");
    image(L"04-Selected");
    drag(0);
    pages.stopMoves();
    ui.feed({Event::Move, p});
    draw();
    check(!pages.movePad->dragging && pages.movePad->playing < 0 && !ui.isDown(id("move pad")) &&
              !(ui.in.held & SCPrimary),
          "deactivation while held releases the grip and local control");
    // The button-up may have gone to another window. The next click must still work.
    tap(id("move replay", 1));
    check(pages.movePad->demonstrating(), "first click after lost capture");
    ui.focusKey(id("move replay", 2));
    key(VK_RETURN);
    for (int n = 0; n < 20; ++n)
        draw();
    check(pages.movePad->playing == 2, "keyboard replay");
    // A wheel report can be the first event in a stationary window.
    // Outside wheel input must leave the preview alone.
    ui.feed({Event::Leave});
    ui.feed({Event::Wheel, {5, 4}, 0, 1, 100.});
    draw();
    check(pages.movePad->demonstrating(), "outside wheel interrupted the room");
    int rolling = 0, dizzy = 0;
    for (int i = 0; i < 140; ++i) {
        if (i < 64) {
            Event wheel{Event::Wheel, p};
            (panel ? wheel.across : wheel.wheel) = dark ? 135. : -135.;
            ui.feed(wheel);
        }
        draw();
        const auto &pad = *pages.movePad;
        check(!pad.demonstrating(), "wheel must interrupt replay");
        if (pad.playing == MovePad::roll && ++rolling == 32)
            image(L"05-Roll");
        if (pad.playing == MovePad::dizzy && ++dizzy == 9)
            image(L"06-Stumble");
    }
    check(rolling > 40 && dizzy > 10 && pages.movePad->playing < 0, "wheel, stumble and recovery");
    tap(id("move replay", MovePad::roll));
    key(VK_ESCAPE);
    check(!pages.inMoves() && pages.topic == 1 && ui.selected(id("try moves")),
          "Escape and keyboard focus");
    prefs.pointerTheme.enabled = true;
    draw();
    image(L"07-Pointer");
    tap(id("try moves"));
    check(pages.inMoves() && prefs.pointerTheme.enabled, "reopen without changing pointer style");
    prefs.enabled = false;
    draw();
    check(!control(id("move replay", 0)).enabled && !pages.movePad->demonstrating(), "paused");
    tap(id("resume moves"));
    check(prefs.enabled && pages.inMoves(), "resume");
    tap(id("moves done"));
    check(!pages.inMoves() && pages.page == Page::Settings, "Done");
    pages.openMoves();
    pages.movePad->replay(1);
    pages.turn(Page::Play);
    check(!pages.inMoves(), "leaving the page releases the practice engine");
    pages.leave();
    std::printf(
        "PASS %dx%d %.0f%% %s, all grips, wheel %d rolling / %d dizzy, focus, pause and pointer-only\n",
        w, h, scale * 100, dark ? "dark" : "light", rolling, dizzy);
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    if (argc != 3 || std::wcscmp(argv[1], L"--move-page"))
        return 2;
    Stage::offstage = true;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        const fs::path root(argv[2]);
        check(root.is_absolute() && fs::create_directory(root), "fresh output folder only");
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM");
        auto studio = Studio::open();
        check(bool(studio), "D3D");
        for (bool dark : {false, true}) {
            tryMoves(*studio, root, 762, 500, 1, dark);
            tryMoves(*studio, root, 380, 616, 1.5, dark);
            tryMoves(*studio, root, 862, 541, 1.25, dark);
            tryMoves(*studio, root, 1060, 680, 1, dark);
        }
        studio.reset();
        CoUninitialize();
        std::printf("PASS %d checks, %d private Windows frames, %d views, no desktop session\n", tests,
                    frames, views);
        return 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "FAIL at frame %d: %s\n", frames, error.what());
        return 1;
    }
}
