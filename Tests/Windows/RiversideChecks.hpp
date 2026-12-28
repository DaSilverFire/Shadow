#pragma once
#include "FollowMenu.hpp"
#include "PetFiles.hpp"

// In-memory inputs only. No installed application, audio device or system cursor is used.
static void namesAndMenus() {
    const wstring paw = L"\U0001f43e", joined = L"\U0001f469\U0001f3fd\u200d\U0001f680", cat = L"\U0001f408\u200d\u2b1b";
    const wstring prefix = L"abcdefghijklmnopq";
    const auto clean = [](const wstring &name) {
        Profile p;
        p.nickname = name;
        return p.clean({}).nickname;
    };
    for (const wstring &one : {paw, joined, cat, wstring(L"e\u0301"), wstring(L"\U0001f1fa\U0001f1f8"),
                               wstring(L"\u1100\u1161\u11a8"), wstring(L"\u0915\u094d\u0937")}) {
        check(letters::stops(one) == vector<size_t>{0, one.size()}, "one complete grapheme");
        check(clean(prefix + one + L"!") == prefix + one, "keep all of the last grapheme");
        wstring repeats;
        for (int i = 0; i < 18; ++i)
            repeats += one;
        check(clean(repeats + one) == repeats, "18 graphemes in profile");
        wstring edited = prefix + L"Z";
        const size_t caret = letters::replace(edited, 1, 2, one + L"extra", Profile::longest);
        check(edited == L"a" + one + prefix.substr(2) + L"Z" && caret == 1 + one.size(), "paste preserves suffix");
    }
    check(clean(L" \u200c\u3000A\u202eB\nC\u2003\u200d") == L"A B C", "trim spaces and joiners, replace controls");
    check(clean(L"x\u0300" + wstring(256, 0x301)) == L"", "a single oversized cluster is never split");
    const wstring exact = L"ab" + wstring(255, 0x301);
    check(narrow(exact).size() == 512 && clean(exact + L"x") == exact && clean(exact + L"\u0301") == L"a", "UTF-8 byte budget");
    check(clean(wstring(1, 0xd800)) == L"\ufffd", "invalid registry surrogate becomes a replacement character");
    check(!std::wcscmp(arrowSize.label(20), L"Tiny") && !std::wcscmp(arrowSize.label(24), L"Medium") &&
          !std::wcscmp(arrowSize.label(28), L"Huge"), "arrow slider labels");
    for (auto family : families)
        for (int tone : {2, 3})
            for (int side : {16, 20, 24, 28, 32, 40, 48, 64}) {
                const int icon = tone + 2 * int(family);
                const auto head = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(icon), IMAGE_ICON, side, side, 0));
                check(head != nullptr, "light and dark tray icons for every family and scale");
                DestroyIcon(head);
            }
    Prefs p;
    const auto a = Program::fileId(L"C:\\One\\play.exe"), b = Program::fileId(L"D:\\Two\\play.exe");
    p.follow(a, L"Play & Paint");
    p.follow(b, L"Play & Paint");
    p.follow(L"play.exe", L"Missing path");
    check(p.followed.size() == 2, "per-app actions require full identities");
    const HMENU menu = CreatePopupMenu();
    FollowMenu list;
    list.append(menu, p.followed);
    const auto first = GetSubMenu(menu, 1), second = GetSubMenu(menu, 2);
    check(first && second && GetMenuItemCount(first) == 4 && GetMenuItemCount(second) == 4, "follow actions on both apps");
    wchar_t left[128]{}, right[128]{};
    GetMenuStringW(menu, 1, left, 128, MF_BYPOSITION);
    GetMenuStringW(menu, 2, right, 128, MF_BYPOSITION);
    check(wstring(left).find(L"one\\play.exe") != wstring::npos && wstring(right).find(L"two\\play.exe") != wstring::npos,
          "duplicate titles show the two paths");
    const UINT useDot = GetMenuItemID(first, 1), appCursor = GetMenuItemID(first, 0), stop = GetMenuItemID(second, 3);
    check(GetMenuState(first, appCursor, MF_BYCOMMAND) & MF_CHECKED, "initial app cursor checked");
    DestroyMenu(menu);
    p.follow(Program::fileId(L"C:\\New\\one.exe"), L"Another app");
    check(list.apply(useDot, p.followed) && p.followed.at(a).cursor == GameMode::Dot &&
          p.followed.at(b).cursor == GameMode::Beside, "app chosen when menu opened");
    check(list.apply(appCursor, p.followed) && p.followed.at(a).cursor == GameMode::Beside, "return to app cursor");
    check(list.apply(stop, p.followed) && !p.followed.contains(b) && p.followed.contains(a) &&
          !list.apply(stop, p.followed) && !list.apply(0, p.followed), "stop one app and ignore stale menu commands");
}

static void riverVoices() {
    for (auto family : {SCSpeciesOtter, SCSpeciesFerret}) {
        const bool otter = family == SCSpeciesOtter;
        check(ToyArt::treat(family) == (otter ? ToyArt::Fish0 : ToyArt::Biscuit0) &&
              wstring(Toys::name(Toy::Fish, family)) == (otter ? L"Fish" : L"Biscuit"), "movement chooses the treat");
        check(greetings(family).size() == std::size(welcome), "all greeting labels");
        for (const auto *file : CatFile::kind(family)) {
            const auto pet = file->open();
            check(file->face && pet && pet->dog && pet->family == family, "resource pair and canine rig");
            for (bool call : {false, true}) {
                const int cue = otter ? (call ? SCVoiceWhistle : SCVoicePeep) : (call ? SCVoiceDook : SCVoiceRustle);
                for (double speed : {.5, 1., 2.}) {
                    auto sound = Voice::wild(cue, file->name, speed);
                    const auto &s = sound.samples;
                    check(sound.rate == 24000 && sound.channels == 1 && s.size() == size_t(24000 * (call ? 1.10 : 2.60) / speed),
                          "voice length follows movement speed");
                    int peak = 0;
                    for (auto sample : s)
                        peak = std::max(peak, std::abs(int(sample)));
                    check(peak >= 1200 && peak <= 1750 && !s.front() && !s.back(), "bounded voice with silent ends");
                    if (speed == 1.)
                        check(s == Voice::wild(cue, file->name, speed).samples, "repeatable voice");
                }
            }
        }
    }
    auto clap = Foley::made(Noise::Clap);
    check(clap.size() == 2280 && *std::max_element(clap.begin(), clap.end()) > 100, "short soft clap");
}

// The same load watcher, model selection and transition used by Desktop::tick.
// The last test starts another load while the first turn is coasting.
static void waitTurns() {
    constexpr double dt = 1. / 60;
    int turns = 0;
    for (const auto &file : CatFile::all()) {
        const auto body = file.open();
        const bool longDog = file.name == L"Frankie" || file.name == L"Pretzel" || file.name == L"Schnitzel";
        for (auto request : {SCWaitChase, SCWaitSpinner}) {
            check(body->waitStyle(request, false) == (longDog ? SCWaitLongDog : request), "only long dogs use the spin");
            check(body->waitStyle(request, true) == SCWaitSpinner, "reduced wait");
        }
        if (!longDog)
            continue;
        for (int variant = 0; variant < (file.name == L"Frankie" ? 3 : 2); ++variant) {
            Profile profile;
            profile.base = file.name;
            profile.nickname = L"River";
            if (variant == 1)
                profile.movement = SCSpeciesFerret;
            if (variant == 2)
                profile.finish.selectLook(PetDesign::find(L"dapple"));
            const auto pet = customized(body, profile, {});
            check(pet && pet->dachshund() && (variant != 1 || pet->movement() == SCSpeciesFerret), "body selects wait");
            for (auto request : {SCWaitChase, SCWaitSpinner})
                for (int event = 0; event <= 4; ++event) {
                    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(314), sc_destroy);
                    sc_use_model(engine.get(), pet->motion());
                    sc_cursor_mode(engine.get(), 2);
                    SCInput in{};
                    in.scale = 1;
                    in.screen = {-1920, -100, 1920, 1080};
                    in.pointer = {-711.25, 431.75};
                    LoadWatch monitor;
                    monitor.chaseNext = request == SCWaitChase;
                    LoadingChase chase;
                    double still = 0;
                    bool started = false, again = false, recovering = false;
                    for (int i = 0; i < 263; ++i) {
                        in.now += dt;
                        in.pressed = i == 142 && event == 1 ? SCPrimary : 0;
                        in.scroll = i == 142 && event == 2 ? 8 : 0;
                        in.held = i >= 142 && i < 156 && event == 3 ? SCPrimary : 0;
                        if (in.held)
                            in.pointer.x += 1.5;
                        const bool busy = (i >= 60 && i < (event == 4 ? 142 : 170)) || (event == 4 && i >= 150 && i < 202);
                        const bool interrupt = in.pressed || in.scroll || in.held;
                        const auto chosen = monitor.step(in.now, busy, true, interrupt, false);
                        const auto wait = pet->waitStyle(chosen, false);
                        if (i == 60)
                            chase.advance(.08, true, 1.);
                        sc_loading(engine.get(), wait);
                        const auto f = sc_step(engine.get(), sc_defaults(), in);
                        SCPortrait p{};
                        sc_portrait(engine.get(), &p);
                        chase.followWait(dt, wait, f.clip, 1., true, false, interrupt);
                        if (i == 59)
                            still = p.elevation;
                        if (i > 70 && i < 142)
                            started |= wait == SCWaitLongDog && f.clip == SCLoading && p.elevation > still + .4;
                        if (i >= 166 && i < 201)
                            again |= wait == SCWaitLongDog && p.elevation > still + .4;
                        if (i >= 70 && i < 142) {
                            check(p.markCount == 0 && !chase.active(), "one dog without a wheel or runners");
                            check(f.hotspot.x == in.pointer.x && f.hotspot.y == in.pointer.y, "wait keeps physical hotspot");
                        }
                        if (interrupt)
                            check(wait == SCWaitOff, "input cancels the load immediately");
                        if (wait == SCWaitOff && i >= 142 && p.elevation > still + .01) {
                            recovering = true;
                            check(f.nextTick <= dt + .00001, "keep drawing while landing");
                        }
                        if (i == 262)
                            check(std::abs(p.elevation - still) < 1e-5 && f.clip != SCLoading, "normal view restored");
                    }
                    check(started && (event != 4 || again) && (event != 0 || recovering), "turn, recovery and restart");
                    ++turns;
                }
        }
    }
    std::printf("%d single-dog turn sequences with normal completion, click, wheel, drag or restart\n", turns);
}

static void riverside() {
    namesAndMenus();
    riverVoices();
    waitTurns();
    std::puts("Names, tray commands, treats, calls, petting and long dogs passed");
}
