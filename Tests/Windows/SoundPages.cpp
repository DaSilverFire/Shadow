// Render the actual controls using private D3D surfaces and feed only
// the page's internal input queue. No real cursor, desktop, keys or audio.
#include "Pages.hpp"
#include "PetFiles.hpp"
#include "Visibility.hpp"
#include "SoundLibrary.hpp"
#include "LivingScene.hpp"
#include "Stage.hpp"
#include <filesystem>
#include <cstdio>
#include <set>

using namespace win;
namespace {
namespace fs = std::filesystem;
int tests, pictures, views;
void check(bool ok, const char *reason) {
    ++tests;
    if (!ok) throw std::runtime_error(reason);
}
void tour(Studio &studio, const fs::path &out, int w, int h, double scale, bool dark) {
    const bool panel = w == 380;
    const auto folder = out / (std::to_wstring(w) + (dark ? L"-dark" : L"-light"));
    check(fs::create_directory(folder), "fresh test");
    const Size size{int(std::lround(w * scale)), int(std::lround(h * scale))};
    auto canvas = studio.canvas(size);
    check(canvas && canvas->page, "offscreen target");
    Prefs p;
    p.modelDirectory = (folder / "Data").wstring();
    p.cat = panel ? L"Biscuit" : L"Shadow";
    const auto cue = sounds::choices(p.movement())[0].key;
    sounds::Library bank((folder / "Sounds").wstring());
    const auto input = folder / "Pocket chime.wav";
    sounds::Samples audio(9000);
    for (int i = 160; i < 8000; ++i)
        audio[size_t(i)] = int16_t((i % 401 < 140 ? 8100 : -6200) * (8000 - i) / 8000);
    const auto bytes = sounds::wave(audio);
    exchange::saveBytes(input.wstring(), bytes.data(), bytes.size(), false);
    int picks = 0;
    House house;
    house.preview = true;
    house.soundTestDirectory = &bank;
    house.soundFile = [&] { ++picks; return input.wstring(); };
    Pages pages(studio, p, house);
    auto &ui = pages.ui;
    ui.reduced = true;
    double t = 2;
    auto frame = [&] {
        pages.draw(*canvas, scale, t += .066, panel ? Where::Panel : Where::Window, dark);
        check(pages.isFine(), "draw");
        ++pictures;
        check(!Voice::previewing(), "no automatic playback");
    };
    const auto capture = [&](const wchar_t *name) {
        frame();
        vector<uint8_t> rgba(size.wide * size.high * 4);
        check(studio.read(*canvas, size, rgba.data(), size.wide * 4), "read back");
        const auto png = encode(rgba.data(), size.wide, size.high);
        check(!png.empty(), "png");
        exchange::saveBytes((folder / (wstring(name) + L".png")).wstring(), png.data(), png.size(), false);
        ++views;
    };
    const auto has = [&](Id key) {
        return std::any_of(ui.controls.begin(), ui.controls.end(), [&](auto &v){ return v.key == key; });
    };
    const auto control = [&](Id key) {
        for (const auto &v : ui.controls)
            if (v.key == key) {
                const auto &b = v.box;
                check(b.x >= -.1 && b.right() <= w + .1 && b.y >= -.1 && b.bottom() <= h + .1, "control out of bounds");
                return v;
            }
        std::printf("Missing control %llu in %d x %d\n", (unsigned long long)key, w, h);
        throw std::runtime_error("missing control");
    };
    const auto use = [&](Id key) {
        if (!control(key).enabled) std::printf("Disabled %s\n", narrow(control(key).name).c_str());
        check(ui.assist(key, true), "control disabled");
        frame();
        frame();
    };
    const auto press = [&](UINT key) {
        Event e{Event::Key};
        e.key = key;
        ui.feed(e);
        frame();
        frame();
    };
    pages.openSounds();
    frame();
    frame();
    check(pages.inSounds() && !p.sound && !control(id("sound play")).enabled, "silent default");
    capture(L"01-Library");
    use(Ui::choiceKey(id("sound scope"), 1));
    use(id("replace sound"));
    for (int i = 0; i < 60 && !bank.has(p.cat, cue); ++i) {
        Sleep(10);
        frame();
    }
    check(picks == 1 && bank.has(p.cat, cue) && !bank.has({}, cue), "replace scope");
    check(*bank.playback(p.cat, cue).custom == audio, "incoming data");
    check(ui.assist(id("cue volume"), false), "focus level");
    press(VK_LEFT);
    check(bank.resolved(p.cat, cue).percent == 95, "keyboard gain");
    use(id("library mute"));
    check(p.sound && control(id("sound play")).enabled, "enable preview");
    capture(L"02-Local");
    use(id("library mute"));
    use(id("original sound"));
    check(bank.resolved(p.cat, cue).clip.empty() && bank.resolved(p.cat, cue).percent == 95, "original and level");
    use(id("reset sound"));
    check(!bank.has(p.cat, cue) && !control(id("reset sound")).enabled, "inherit after reset");
    if (panel) use(id("browse sounds"));
    control(id("cue", cue.id));
    if (w == 762 && !dark) {
        std::set<int> seen;
        const auto rows = sounds::choices(p.movement());
        for (int i = 0; i < 28; ++i) {
            for (const auto &r : rows)
                if (has(id("cue", r.key.id))) seen.insert(r.key.id);
            if (seen.size() == rows.size()) break;
            press(VK_NEXT);
        }
        check(seen.size() == 41, "every cue reachable in smallest window");
    }
    const auto list = control(id("find sound")).box;
    ui.feed({Event::Move, {list.x + 33, list.bottom() + 26}});
    Event wheel{Event::Wheel};
    wheel.at = {list.x + 33, list.bottom() + 26};
    wheel.wheel = 6000;
    ui.feed(wheel);
    frame();
    frame();
    const auto chord = id("cue", int(Noise::Chord));
    control(chord);
    capture(L"03-End");
    use(chord);
    check(control(id("cue volume")).name.find(L"Chord") != wstring::npos, "choose last sound");
    if (panel) use(id("browse sounds"));
    check(ui.assist(id("find sound"), false), "search focus");
    for (wchar_t c : wstring(L"squeak")) {
        Event letter{Event::Letter};
        letter.key = c;
        ui.feed(letter);
        frame();
    }
    frame();
    check(!has(chord), "search filtered");
    use(id("cue", int(Noise::Squeak)));
    check(control(id("cue volume")).name.find(L"Squeaky") != wstring::npos, "choose by name");
    use(id("sound done"));
    check(!pages.inSounds() && !p.sound, "close");
    control(id("sound library"));
    capture(L"04-Reactions");
    use(id("sound library"));
    check(pages.inSounds(), "reopen");
    press(VK_ESCAPE);
    check(!pages.inSounds(), "Escape");
    if (w >= 850) {
        use(id("sound shortcut"));
        check(pages.inSounds(), "header shortcut");
        use(id("sound done"));
    }
    use(Ui::choiceKey(id("settings topics"), panel ? 3 : 2));
    check(has(id("open at login")), "sign-in setting");
    capture(L"05-Apps");
    use(id("visibility shortcuts"));
    capture(L"06-Shortcuts");
    for (int slot : {0, 1}) {
        use(id("change key", slot));
        use(Ui::choiceKey(id("key group"), 1));
        use(id("key letter", 'H'));
        if (slot == 0) {
            check(!control(id("key save")).enabled, "plain H blocked");
            use(id("key modifier", 0));
            use(id("key modifier", 1));
            check(!control(id("key save")).enabled, "duplicate rejected");
        }
        use(Ui::choiceKey(id("key group"), 0));
        use(id("key letter", VK_F24));
        check(control(id("key save")).enabled, "F24 can be selected");
        if (slot == 0) capture(L"07-Bind");
        use(Ui::choiceKey(id("key group"), 2));
        use(id("key letter", '1'));
        check(control(id("key save")).enabled, "modified digit accepted");
        use(id("key default"));
        if (slot == 1) capture(L"08-Letters");
        use(id("keys done"));
    }
    use(id("keys done"));
    check(!pages.keyPage && !keys::bindings().armed(), "no OS registration");
    check(!house.live && !p.sound, "no live desktop or sound");
    pages.leave();
    std::printf("PASS %d x %d at %.0f%% %s, local import, level, reset, search, last row and both key pickers\n",
                w, h, scale * 100, dark ? "dark" : "light");
}

void drag() {
    Prefs p;
    p.living.windows = false;
    LivingScene scene(44);
    scene.petsReady(true);
    LivingFrame frame;
    frame.add({0, 0, 1280, 720}, 0, 1.);
    frame.size = 106;
    int held = 0;
    for (int i = 0; i < 140; ++i) {
        frame.now = 1 + i / 60.;
        frame.pointer = {426 + i * 1.7, 370};
        frame.dragging = i >= 55 && i < 83;
        scene.step(p, frame);
        held += scene.follower().holding == SCHoldNote;
    }
    check(held >= 20 && !scene.follower().holding, "living follower drag and release");
    std::printf("PASS isolated Living Desktop drag and release, %d carrying frames\n", held);
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    if (argc != 3 || std::wcscmp(argv[1], L"--sound-pages")) return 2;
    Stage::offstage = true;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        const fs::path dir(argv[2]);
        check(dir.is_absolute() && fs::create_directory(dir), "private output only");
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM");
        auto studio = Studio::open();
        check(bool(studio), "D3D");
        drag();
        for (bool dark : {false, true}) {
            tour(*studio, dir, 762, 500, 1, dark);
            tour(*studio, dir, 380, 616, 1.5, dark);
            tour(*studio, dir, 862, 541, 1.25, dark);
            tour(*studio, dir, 1060, 680, 1, dark);
        }
        studio.reset();
        CoUninitialize();
        std::printf("PASS %d checks %d private frames %d PNGs, no desktop control or playback\n", tests, pictures, views);
        return 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "FAIL after %d checks, %d frames: %s\n", tests, pictures, error.what());
        return 1;
    }
}
