// A local companion to the Mac Faces preview. No desktop engine, cursor guard,
// global input, automatic updater or entry point for applying a package.
#include "Front.hpp"
#include "EffectMixer.hpp"
#include "PetFiles.hpp"
#include "CreatorRoom.hpp"
#include "ProfileRoot.hpp"
#include <shellapi.h>
#ifndef SHADOW_ROOM_PREVIEW
#error Build this launcher only with the isolated preview objects
#endif

namespace win {
namespace {
constexpr UINT trayMessage = WM_APP + 72, reopen = WM_APP + 73;
constexpr wchar_t controller[] = L"ShadowFacesPreview088";

// The little lit house is distinct from the installed pet in either taskbar theme.
HICON houseIcon() {
    const int side = std::clamp(GetSystemMetrics(SM_CXSMICON), 16, 96);
    BITMAPINFO bits{};
    bits.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bits.bmiHeader.biWidth = side;
    bits.bmiHeader.biHeight = -side;
    bits.bmiHeader.biPlanes = 1;
    bits.bmiHeader.biBitCount = 32;
    void *out = nullptr;
    HBITMAP color = CreateDIBSection(nullptr, &bits, DIB_RGB_COLORS, &out, nullptr, 0);
    vector<uint8_t> blank(((side + 15) / 16) * 2 * side);
    HBITMAP mask = CreateBitmap(side, side, 1, 1, blank.data());
    HICON icon = nullptr;
    if (color && mask && out) {
        auto *dst = static_cast<uint32_t *>(out);
        for (int j = 0; j < side; ++j)
            for (int i = 0; i < side; ++i) {
                uint32_t n = 0, light = 0;
                for (int sy = 0; sy < 4; ++sy)
                    for (int sx = 0; sx < 4; ++sx) {
                        const double x = std::abs((i + (sx + .5) / 4) * 20 / side - 10),
                                     y = (j + (sy + .5) / 4) * 20 / side;
                        if (std::hypot(x, y - 10) > 9.75)
                            continue;
                        ++n;
                        light += (x < 7 && std::abs(y - 3.9 - .79 * x) < 1.28) ||
                                 (x < 5.1 && y > 4 + .79 * x && y < 15.9 && (x > 1.65 || y < 11.2));
                    }
                const auto c = [&](int on, int off) {
                    return (light * on + (n - light) * off + 8) / 16;
                };
                *dst++ = c(255, 255) << 24 | c(255, 43) << 16 | c(212, 32) << 8 | c(88, 55);
            }
        ICONINFO ii{TRUE, 0, 0, mask, color};
        icon = CreateIconIndirect(&ii);
    }
    if (color)
        DeleteObject(color);
    if (mask)
        DeleteObject(mask);
    return icon;
}

struct Preview {
    Prefs prefs = Prefs::load();
    std::unique_ptr<Front> front;
    HWND controllerWindow = nullptr;
    HICON icon = houseIcon();
    NOTIFYICONDATAW tray{};
    const UINT explorer = RegisterWindowMessageW(L"TaskbarCreated");
    ~Preview() {
        front.reset();
        if (tray.hWnd)
            Shell_NotifyIconW(NIM_DELETE, &tray);
        if (controllerWindow)
            DestroyWindow(controllerWindow);
        if (icon)
            DestroyIcon(icon);
    }
    void showHouse(bool update = false) {
        if (!icon)
            return;
        tray.cbSize = sizeof tray;
        tray.hWnd = controllerWindow;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        tray.uCallbackMessage = trayMessage;
        tray.hIcon = icon;
        const auto tip = L"Shadow Faces Preview · Open compact view" + front->timerLabel();
        lstrcpynW(tray.szTip, tip.c_str(), 128);
        Shell_NotifyIconW(update ? NIM_MODIFY : NIM_ADD, &tray);
    }
    void menu() {
        const auto menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 1, L"Open preview");
        front->studioMenu(menu);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, 2, L"Quit preview");
        POINT at{};
        GetCursorPos(&at);
        SetForegroundWindow(controllerWindow);
        const auto id = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y,
                                         controllerWindow, nullptr);
        PostMessageW(controllerWindow, WM_NULL, 0, 0);
        DestroyMenu(menu);
        if (id == 1)
            front->open();
        else if (id == 2)
            PostQuitMessage(0);
        else if (id)
            front->studioCommand(id);
    }
    static LRESULT CALLBACK respond(HWND w, UINT msg, WPARAM a, LPARAM b) {
        if (msg == WM_NCCREATE)
            SetWindowLongPtrW(
                w, GWLP_USERDATA,
                reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(b)->lpCreateParams));
        auto *self = reinterpret_cast<Preview *>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (!self || !self->front)
            return DefWindowProcW(w, msg, a, b);
        if (msg == self->explorer)
            self->showHouse();
        else if (msg == trayMessage && LOWORD(b) == WM_LBUTTONUP) {
            NOTIFYICONIDENTIFIER id{};
            id.cbSize = sizeof id;
            id.hWnd = w;
            id.uID = 1;
            RECT rc{};
            if (FAILED(Shell_NotifyIconGetRect(&id, &rc))) {
                POINT point{};
                GetCursorPos(&point);
                rc = {point.x - 8, point.y - 8, point.x + 8, point.y + 8};
            }
            self->front->fromTray(rc);
        } else if (msg == trayMessage && LOWORD(b) == WM_RBUTTONUP)
            self->menu();
        else if (msg == reopen)
            self->front->open();
        else if (msg == WM_CLOSE)
            PostQuitMessage(0);
        else if (msg == WM_SETTINGCHANGE || msg == WM_THEMECHANGED)
            self->front->refresh();
        else
            return DefWindowProcW(w, msg, a, b);
        return 0;
    }
    int run() {
        WNDCLASSW wc{};
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = controller;
        wc.lpfnWndProc = respond;
        if (!RegisterClassW(&wc))
            return 1;
        controllerWindow = CreateWindowExW(WS_EX_TOOLWINDOW, controller, SHADOW_WINDOW_TITLE, WS_POPUP,
                                           0, 0, 0, 0, nullptr, nullptr, wc.hInstance, this);
        if (!controllerWindow)
            return 1;
        const auto quit = [] { PostQuitMessage(0); };
        front = std::make_unique<Front>(prefs, Front::Program{[this] {
                                                                  prefs.save();
                                                                  front->refresh();
                                                              },
                                                              quit, quit, nullptr, [this] { showHouse(true); }});
        if (!front->open())
            return 1;
        showHouse();
        for (MSG m{};;) {
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT)
                    return int(m.wParam);
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            const HANDLE timer = front->clock();
            const double wait = front->tick();
            MsgWaitForMultipleObjectsEx(timer ? 1 : 0, timer ? &timer : nullptr,
                                        wait > 1000 ? INFINITE : DWORD(std::ceil(wait * 1000)) + 1,
                                        QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }
};

// The packaged preview can exercise its real pages in a private, offscreen
// canvas. This mode never opens a window, starts the tray or saves preferences.
int checkRoom() {
    const auto studio = Studio::open();
    if (!studio)
        return 1;
    // Exercise all ten JPEGs and both transparent alcoves in the extracted
    // executable. The regular page test alone can pass with a solid fallback.
    {
        const Size size{320, 100};
        auto target = studio->canvas(size);
        if (!target || !target->page)
            return 1;
        Ui ink(*studio);
        for (bool night : {false, true}) {
            const auto name = night ? L"ROOM_ACCENTS_NIGHT" : L"ROOM_ACCENTS_DAY";
            int width = 0, height = 0;
            if (decode(Resource::find(name, L"PNG"), width, height).empty() || width != 832 || height != 520)
                return 1;
            for (int scene = RoomArt::Sunroom; scene <= RoomArt::Pond; ++scene) {
                ink.begin(*target, 1, 0, {});
                bool complete = studio->rooms.view(ink, {0, 0, 320, 100}, scene, night);
                if (scene == RoomArt::Orchard)
                    complete &= studio->rooms.alcove(ink, {80, 0, 160, 100}, RoomArt::Sunroom, night);
                if (!ink.end() || !complete)
                    return 1;
            }
        }
        if (studio->rooms.uploads() != 12)
            return 1;
    }
    Prefs prefs;
    prefs.sound = false;
    House house;
    house.preview = true;
    auto session = std::make_unique<Pages>(*studio, prefs, house);
    auto &pages = *session;
    pages.ui.reduced = true;
    double t = 10;
    int frames = 0;
    for (bool compact : {false, true})
        for (bool dark : {false, true})
            for (Page p : {Page::Cats, Page::Play, Page::Settings, Page::Studio}) {
                const auto size = compact ? Size{380, int(Pages::height(p))} : Size{862, 541};
                const auto canvas = studio->canvas(size);
                if (!canvas)
                    return 1;
                prefs.playScene = dark ? 3 : 4;
                pages.turn(p);
                for (int view = 0; view < (p == Page::Studio ? 5 : 1); ++view) {
                    if (p == Page::Studio) {
                        if (view == 4)
                            pages.openPhoto();
                        else
                            pages.openTool(Pages::Tool(view));
                        if (view == 0)
                            house.life->play(prefs.cat, SCTrickHeartPaws, t);
                    }
                    pages.draw(*canvas, 1, t += .04, compact ? Where::Panel : Where::Window, dark);
                    vector<uint8_t> bytes(size_t(size.wide) * size.high * 4);
                    if (!pages.isFine() || !studio->read(*canvas, size, bytes.data(), size_t(size.wide) * 4))
                        return 1;
                    size_t ink = 0;
                    for (size_t i = 4; i < bytes.size(); i += 4)
                        ink += std::abs(int(bytes[i]) - int(bytes[0])) > 22;
                    if (ink < size_t(size.wide * size.high / 100))
                        return 1;
                    ++frames;
                }
            }
    // Exercise quitting while the camera still owns the last print and
    // all four scene thumbnails. Only report success after final release.
    if (!pages.inPhoto())
        return 1;
    session.reset();
    const std::string line = "PASS Shadow Preview " SHADOW_LABEL ", " + std::to_string(frames) +
                             " views, 10 panoramas, 2 alcoves and 2 detail sheets, four pages plus Studio tools and Photo, "
                             "two sizes and themes, closed with Photo open, no desktop session\r\n";
    DWORD bytes = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &bytes, nullptr);
    return 0;
}

// Read the actual packaged bank through both the engine and the adapter.
// This command never starts a device, opens a window or saves preferences.
int checkSound() {
    const auto bank = Foley::bank();
    if (!bank || bank.size > INT32_MAX || Prefs{}.sound)
        return 1;
    const int bytes = int(bank.size);
    size_t count = 0;
    for (int id = SCFXPaw; id < SCFXCount; ++id)
        for (int take = 0; take < SCSoundTakes; ++take) {
            const int frames = sc_sound_effect(bank.data, bytes, id, take, nullptr, 0);
            if (frames <= 0 || frames > SCSoundRate)
                return 1;
            vector<int16_t> reference(size_t(frames), 0);
            if (sc_sound_effect(bank.data, bytes, id, take, reference.data(), frames) != frames)
                return 1;
            balance(reference, id == SCFXPaw || id == SCFXPaws || id == SCFXNibble);
            if (Foley::sample(Noise(id), take, bank) != reference)
                return 1;
            ++count;
        }
    for (const auto family : families)
        for (bool call : {true, false}) {
            Cat pet;
            pet.family = family;
            pet.name = speciesInfo(family).favorite;
            const auto actor = narrow(pet.name);
            const int cue = Voice::cueFor(family, call);
            const int frames = sc_sound_voice(bank.data, bytes, family, cue, actor.c_str(), 1, nullptr, 0);
            if (frames <= 0 || frames > 3 * SCSoundRate)
                return 1;
            vector<int16_t> reference(size_t(frames), 0);
            if (sc_sound_voice(bank.data, bytes, family, cue, actor.c_str(), 1, reference.data(), frames) != frames)
                return 1;
            balance(reference, cue == SCVoicePurr);
            const auto voice = Voice::sample(pet, cue, 1, bank);
            if (cue == SCVoiceMeow) {
                auto original = Voice::wave(Resource::find(L"MEOW", L"WAVE"));
                balance(original.samples, false);
                if (original.rate != 32000 || original.samples.size() != 30720 || voice.rate != original.rate ||
                    voice.channels != 1 || voice.samples != original.samples)
                    return 1;
            } else if (voice.rate != SCSoundRate || voice.channels != 1 || voice.samples != reference)
                return 1;
            ++count;
        }
    if (count != 145)
        return 1;
    const std::string line = "PASS Shadow Preview " SHADOW_LABEL
                             ", original 32000 Hz cat meow, 117 effect takes and 27 other voices at 24000 Hz, muted by default, silent readback\r\n";
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &written, nullptr);
    return 0;
}

// Exercise the actual skinned geometry, button handlers and practice pad
// without starting the desktop or connecting to any other application.
int checkDrawing() {
    auto studio = Studio::open();
    if (!studio)
        return 1;
    constexpr int side = 224;
    auto tile = studio->canvas({side, side});
    if (!tile)
        return 1;
    int count = 0;
    for (const auto &file : CatFile::all()) {
        if (!file.inside)
            continue;
        const auto cat = file.open();
        if (!cat)
            return 1;
        SCPortrait p{};
        sc_model_portrait(cat->motion(), SCIdle, .085, -.24, side * .83, &p);
        vector<uint8_t> brush(side * side * 4), pencil(brush.size());
        for (auto tool : {SCArtBrush, SCArtPencil}) {
            studio->clear(*tile);
            auto &bytes = tool == SCArtBrush ? brush : pencil;
            if (!studio->draw(*cat, p, *tile, side * .5, side * .635, true, true, nullptr, true, tool) ||
                !studio->read(*tile, tile->size, bytes.data(), side * 4))
                return 1;
        }
        int different = 0;
        for (size_t i = 0; i < brush.size(); i += 4)
            different += std::abs(int(brush[i + 2]) - pencil[i + 2]) + std::abs(int(brush[i]) - pencil[i]) > 40;
        if (different < 45)
            return 1;
        ++count;
    }
    if (count != 12)
        return 1;
    Prefs prefs;
    House house;
    house.preview = true;
    double t = 15;
    for (bool panel : {false, true})
        for (bool dark : {false, true}) {
            const auto size = panel ? Size{380, int(Pages::height(Page::Settings))} : Size{762, 500};
            auto canvas = studio->canvas(size);
            if (!canvas)
                return 1;
            Pages pages(*studio, prefs, house);
            pages.ui.reduced = true;
            pages.turn(Page::Settings);
            pages.topic = 2;
            const auto frame = [&] {
                pages.draw(*canvas, 1, t += .03, panel ? Where::Panel : Where::Window, dark);
                return pages.isFine();
            };
            const auto use = [&](Id key) { return pages.ui.assist(key, true) && frame() && frame(); };
            if (!frame() || !use(id("drawing tools")) || !pages.inDrawing())
                return 1;
            const auto p = pages.practicePad()->paper.middle();
            pages.ui.feed({Event::Down, p, SCPrimary});
            pages.ui.feed({Event::Move, p + Spot{22, 19}});
            pages.ui.feed({Event::Up, p + Spot{50, 5}, SCPrimary});
            if (!frame() || !frame() || pages.practicePad()->ink.size() != 1 ||
                pages.practicePad()->ink.front().points.size() != 3 || !use(id("practice tool", 1)) ||
                pages.practicePad()->brush || !use(id("turn artist")) || !use(id("undo stroke")) ||
                !pages.practicePad()->ink.empty() || !use(id("drawing done")) || pages.inDrawing())
                return 1;
        }
    const std::string line = "PASS Shadow Preview " SHADOW_LABEL
                             ", two 3D tools on 12 starters, sketch, turn, undo, exit, both themes and sizes\r\n";
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &written, nullptr);
    return 0;
}

// Open each starter recipe in the real editor, using only this copy's
// adjacent samples. This check never creates a window or saves preferences.
int checkCustom(bool wild = false) {
    const auto studio = Studio::open();
    if (!studio)
        return 1;
    House house;
    house.preview = true;
    double time = 3.;
    int index = 0;
    const vector<wstring> names = wild ? vector<wstring>{L"Sprout", L"Campfire", L"Orbit"}
                                       : vector<wstring>{L"Tea Cake", L"Sea Glass", L"Night Sky", L"Honey Bun"};
    for (const auto &name : names) {
        try {
            const auto dir = wild ? L"Creator\\WildStudio\\" : L"Creator\\CustomStudio\\";
            const wstring path = folderOf(thisFile()) + dir + name + L".shadowpet";
            auto recipe = exchange::read(path, SCSpeciesCat);
            const auto original = recipe.profile;
            if (!recipe.pet || recipe.mesh || original.nickname != name ||
                (wild ? original.finish.groom.empty()
                      : (original.finish.regions.empty() || original.finish.proportions.empty())))
                return 1;
            const bool dark = index++ % 2 != 0;
            const auto size = dark ? Size{762, 500} : Size{862, 541};
            const auto canvas = studio->canvas(size);
            if (!canvas)
                return 1;
            Prefs p;
            Pages pages(*studio, p, house);
            pages.ui.reduced = true;
            pages.imported(std::move(recipe));
            const auto step = [&] {
                pages.draw(*canvas, 1, time += .05, Where::Window, dark);
                return pages.isFine() && pages.isCustomizing();
            };
            const auto use = [&](Id key) { return pages.ui.assist(key, true) && step() && step(); };
            const auto sheet = [&](const wchar_t *title) {
                for (const auto &control : pages.ui.controls)
                    if (control.group == id("sheets") && control.name == title)
                        return use(control.key);
                return false;
            };
            if (!step() || !sheet(L"Shape"))
                return 1;
            if (wild) {
                if (pages.portable().profile.finish != original.finish || !use(id("jump shape", 0)) ||
                    !use(Ui::choiceKey(id("head"), 3)) || pages.portable().profile.finish.groom.head != 1 ||
                    !use(id("reset features")) || !pages.portable().profile.finish.groom.empty() ||
                    pages.portable().profile.finish.coat != original.finish.coat)
                    return 1;
                continue;
            }
            if (!use(Ui::choiceKey(id("build presets"), 2)) ||
                pages.portable().profile.finish.proportions[BodyShape::Build] != 100 ||
                pages.portable().profile.finish.regions != original.finish.regions ||
                !sheet(L"Colors") || !use(Ui::choiceKey(id("preview paws"), 1)) ||
                pages.pawPreview() != 1. || !use(Ui::choiceKey(id("dye", 3), 2)) ||
                pages.portable().profile.finish.beans != 0xf3736bu || pages.pawPreview() != 1. ||
                !use(Ui::choiceKey(id("preview paws"), 0)) || pages.pawPreview() != 0.)
                return 1;
        } catch (const std::exception &) {
            return 1;
        }
    }
    const std::string line = std::string("PASS Shadow Preview " SHADOW_LABEL) +
        (wild ? ", three Wild Studio recipes, grooming and independent reset\r\n"
              : ", four custom recipes, build presets, color zones retained, hold and recolor paw pads, both layouts and themes\r\n");
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &written, nullptr);
    return 0;
}

// Both examples use starters. This path must stay usable offline in a fresh
// profile. No controller, input hooks, settings save or visible windows.
int checkWorkshop() {
    try {
        const auto studio = Studio::open();
        if (!studio) return 1;
        double seconds = 3;
        for (int i = 0; i < 2; ++i) {
            const wstring path = folderOf(thisFile()) + L"Creator\\Workshop\\" +
                                 (i ? L"Valentine.shadowpet" : L"Eclipse.shadowpet");
            auto design = exchange::read(path, SCSpeciesCat);
            const auto original = design.profile;
            const auto &details = original.finish.creator.get();
            if (!design.pet || design.mesh || details.dabs.empty() || details.parts.empty() ||
                details.face.empty() || !details.matches(design.pet->model)) return 1;
            const auto page = studio->canvas(i ? Size{1152, 720} : Size{762, 500});
            if (!page) return 1;
            House house;
            house.preview = true;
            Prefs preferences;
            // Exercise the same editor, but give it an unused scratch key.
            preferences.modelDirectory = (updates::fs::temp_directory_path() / Prefs::newId()).wstring();
            Pages pages(*studio, preferences, house);
            pages.ui.reduced = true;
            pages.imported(std::move(design));
            const auto frame = [&] {
                pages.draw(*page, 1., seconds += .024, Where::Window, i != 0);
                return pages.isFine() && pages.isCustomizing();
            };
            const auto use = [&](Id key) { return pages.ui.assist(key, true) && frame() && frame(); };
            const auto tab = [&](int n) { return use(Ui::choiceKey(id("work pages"), n)); };
            if (!frame() || !use(id("open creator", CreatorRoom::Paint)) ||
                !use(id("work raise")) || pages.portable().profile.finish == original.finish ||
                !use(id("work undo")) || !tab(CreatorRoom::Face) ||
                !use(id("work feature", 1)) || !tab(CreatorRoom::Wearables) ||
                !use(id("work motion")) || !use(id("work act", 5)) ||
                !use(id("work edit")) || !use(id("work apply")) ||
                pages.portable().profile != original) return 1;
        }
        const std::string line = "PASS Shadow Faces Preview " SHADOW_LABEL
            ", Eclipse and Valentine, editable paint layers, undo, face, accessories, blink, unchanged drafts and two themes\r\n";
        DWORD written = 0;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &written, nullptr);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL workshop check: %s\n", e.what());
        return 1;
    }
}

// Headless readback of the files next to this exact executable. Avoid the
// settings store and the real preview profile even if the app is open.
int checkFaces() {
    try {
        const auto studio = Studio::open();
        if (!studio) return 1;
        const auto page = studio->canvas({940, 652});
        if (!page) return 1;
        int sample = 0;
        for (const auto *name : {L"Solstice", L"Truffle", L"Sorbet"}) {
            const auto path = folderOf(thisFile()) + L"Creator\\Faces\\" + name + L".shadowpet";
            auto design = exchange::read(path, SCSpeciesCat);
            const auto original = design.profile;
            const auto &art = original.finish.creator->expressions;
            if (!design.pet || design.mesh || !art.active() || !art.valid()) return 1;
            Prefs preferences;
            preferences.modelDirectory = (updates::fs::temp_directory_path() / Prefs::newId()).wstring();
            House house;
            house.preview = true;
            Pages pages(*studio, preferences, house);
            pages.ui.reduced = true;
            pages.imported(std::move(design));
            double time = 1;
            const auto frame = [&] {
                pages.draw(*page, 1., time += .024, Where::Window, sample == 1);
                return pages.isFine() && pages.isCustomizing();
            };
            const auto use = [&](Id key) { return pages.ui.assist(key, true) && frame() && frame(); };
            if (!frame() || !use(id("open creator", CreatorRoom::Face))) return 1;
            for (int c = 0; c < 3; ++c) {
                if (!use(Ui::choiceKey(id("art feature"), c))) return 1;
                const int swap = art.kind(c) < 0 ? 1 : 2;
                if (!use(id("art mode", swap)) || pages.portable().profile.finish == original.finish ||
                    !use(id("work undo")) || pages.portable().profile.finish != original.finish) return 1;
            }
            if (!use(id("work motion")) || !use(id("work act", 5)) || !use(id("work act", 6)) ||
                !use(id("work edit")) || !use(id("work apply")) ||
                pages.portable().profile != original) return 1;
            ++sample;
        }
        const std::string line = "PASS Shadow Faces Preview " SHADOW_LABEL
            ", three v3 pets, 9 feature swaps and undos, blink and voice, unchanged designs\r\n";
        DWORD written = 0;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), DWORD(line.size()), &written, nullptr);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL faces check: %s\n", e.what());
        return 1;
    }
}

int launch(int argc, wchar_t **argv) {
    if (argc > 1) {
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-faces"))
            return checkFaces();
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-creator"))
            return checkWorkshop();
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-wild"))
            return checkCustom(true);
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-custom"))
            return checkCustom();
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-drawing"))
            return checkDrawing();
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-sound"))
            return checkSound();
        if (argc == 2 && !std::wcscmp(argv[1], L"--check-room"))
            return checkRoom();
        if (!std::wcscmp(argv[1], L"--pet-guide") || !std::wcscmp(argv[1], L"--check-pet") ||
            !std::wcscmp(argv[1], L"--check-clips"))
            return exchange::command(argc - 1, argv + 1);
        return 2;
    }
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\ShadowFacesPreview088");
    if (!mutex)
        return 1;
    int result = 0;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const HWND other = FindWindowW(controller, nullptr))
            PostMessageW(other, reopen, 0, 0);
    } else
        result = Preview{}.run();
    CloseHandle(mutex);
    return result;
}
} // namespace
} // namespace win

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    if (FAILED(OleInitialize(nullptr)))
        return 1;
    int n = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &n);
    int result = 1;
    try {
        if (args)
            result = win::launch(n, args);
    } catch (const std::exception &) {
        result = 1;
    }
    if (args)
        LocalFree(args);
    OleUninitialize();
    return result;
}
