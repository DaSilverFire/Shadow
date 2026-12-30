// Run only in a disposable Windows profile. The caller must name an empty
// preview root below LocalAppData. The regular Shadow data is never opened.
#include "Front.hpp"
#include "LivingHost.hpp"
#include "MovePad.hpp"
#include "ProfileRoot.hpp"
#include "StudioPresets.hpp"
#include <shlobj.h>
#ifndef SHADOW_ROOM_PREVIEW
#error Preview profile test requires isolated objects
#endif
using namespace win;
namespace {
using updates::Path;
using updates::require;

struct ScratchKey {
    wstring test = L"Software\\RoomTest-" + updates::freshId();
    HKEY root = nullptr;
    ScratchKey() {
        DWORD created = 0;
        require(RegCreateKeyExW(HKEY_CURRENT_USER, test.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
                                &root, &created) == ERROR_SUCCESS &&
                    created == REG_CREATED_NEW_KEY,
                "create test registry");
        require(RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS,
                "test registry redirect");
    }
    ~ScratchKey() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(root);
            RegDeleteTreeW(HKEY_CURRENT_USER, test.c_str());
        }
    }
};

void run(const Path &root, const Path &sample, bool all) {
    ScratchKey key;
    constexpr auto sentinel = L"Software\\ShadowCat\\Companion";
    constexpr auto earlier = L"Software\\ShadowCat\\RoomPreview044";
    constexpr auto illustrated = L"Software\\ShadowCat\\RoomPreview050";
    constexpr auto threeD = L"Software\\ShadowCat\\RoomPreview3D050";
    constexpr auto sound = L"Software\\ShadowCat\\SoundPreview050";
    constexpr auto firstArt = L"Software\\ShadowCat\\ArtStudioPreview050";
    constexpr auto art = L"Software\\ShadowCat\\ArtStudioPreview072";
    constexpr auto previous = L"Software\\ShadowCat\\CustomStudioPreview074";
    constexpr auto wild = L"Software\\ShadowCat\\Preview078";
    constexpr auto prior = L"Software\\ShadowCat\\Preview084";
    constexpr auto workshop = L"Software\\ShadowCat\\CreatorPreview086";
    constexpr auto faces = L"Software\\ShadowCat\\FacesPreview088";
    constexpr auto living = L"Software\\ShadowCat\\LivingPreview094";
    constexpr auto wallpaper = L"Software\\ShadowCat\\WallpaperPreview096";
    constexpr auto trail = L"Software\\ShadowCat\\TrailPreview098";
    constexpr auto undercover = L"Software\\ShadowCat\\UndercoverPreview100";
    constexpr auto imprint = L"Software\\ShadowCat\\ImprintPreview102";
    constexpr auto lift = L"Software\\ShadowCat\\LiftPreview104";
    constexpr auto library106 = L"Software\\ShadowCat\\SoundLibraryPreview106";
    constexpr auto drag116 = L"Software\\ShadowCat\\DragPreview116";
    constexpr auto habitats132 = L"Software\\ShadowCat\\HabitatsPreview132";
    constexpr auto preview = L"Software\\ShadowCat\\PlayroomPreview134";
    PWSTR app = nullptr;
    require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &app)), "local profile");
    const auto expected = Path(app) / L"Shadow Playroom Preview 0.7.0 (134)";
    CoTaskMemFree(app);
    require(root == expected && !updates::fs::exists(root), "use a fresh preview profile");
    const DWORD previousSize = 58;
    require(RegSetKeyValueW(HKEY_CURRENT_USER, sentinel, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS,
            "seed regular settings");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, earlier, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed previous preview");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, illustrated, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed illustrated preview");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, threeD, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed 3D Rooms");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, sound, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed Sound Preview");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, firstArt, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed first Art Studio Preview");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, art, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed Art Studio 72");
    require(RegSetKeyValueW(HKEY_CURRENT_USER, previous, L"Size", REG_DWORD, &previousSize,
                            sizeof previousSize) == ERROR_SUCCESS, "seed Custom Studio 74");
    for (auto key : {wild, prior, workshop, faces, living, wallpaper, trail, undercover, imprint, lift, library106, drag116, habitats132})
        require(RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Size", REG_DWORD, &previousSize,
                                sizeof previousSize) == ERROR_SUCCESS, "seed previous preview");
    Prefs p = Prefs::load();
    require(p.living.residents[0] == L"Biscuit" && p.living.residents[1].empty() &&
            !p.living.button && !p.living.pointerPlay, "first preview has a practice companion only");
    p.living.dismiss(0);
    p.save();
    require(Prefs::load().living.residents[0].empty(), "saved empty room is intentional");
    require(!p.pointerTheme.enabled, "cursor-only mode is opt-in");
    p.pointerTheme = {true, 5, 14};
    require(p.size != previousSize && p.cat == L"Shadow" && !p.sound &&
                p.drawing.mode == DrawingMode::Auto && p.drawing.extra.empty(),
            "preview starts with independent defaults");
    const wstring extra = Program::fileId(L"C:\\Art\\TestPad.exe");
    p.drawing.mode = DrawingMode::Pencil;
    require(p.drawing.add(extra, L"Test pad") && p.drawing.add(L"app:example_abc!pad", L"Second app"),
            "extra drawing apps");
    const auto game = Program::fileId(L"C:\\ShadowTests\\Tempo.exe");
    require(p.rhythm.rules.empty() && p.rhythm.add(game, L"Tempo") && !p.rhythm.rules.at(game).automatic,
            "new game rule requires explicit opt-in");
    p.rhythm.rules.at(game) = {L"Tempo", 163, true};
    p.size = 84;
    p.playScene = 4;
    p.routines = {true, 117, 5, SCTrickWiggle};
    p.dot = studioPalettes[3].sample(p.dot);
    for (const auto game : roomGames) {
        Round round{game};
        round.score = round.goal();
        round.seconds = 13;
        round.attempts = (game == RoomGame::Bells || game == RoomGame::Stars) ? 0 : 3;
        require(p.playRecords.record(round), "first score");
    }
    p.favoritePets.insert(L"Honey");
    p.choose(L"Biscuit");
    Profile custom;
    custom.nickname = L"Cinnamon";
    custom.base = L"Biscuit";
    custom.made = 300;
    for (int i = 0; i < FurColors::Count; ++i)
        custom.finish.regions[i] = i == 0 ? 0 : i == 1 ? 0xffffff : 0x13406c + i * 21;
    custom.finish.proportions.amounts = {-100, 100, -1, 1, 2, 49, -83, 90, -97};
    custom.finish.groom = {4, 1, 6, 100, 0};
    const auto pet = Prefs::newId();
    p.keep(pet, custom);
    p.choose(pet);
    p.favoritePets.insert(custom.base);
    require(p.lookbook.capture(p, L"Original"), "first look");
    auto second = custom;
    second.nickname = L"Sage";
    second.made++;
    second.finish.regions[FurColors::Head] = 0x568165;
    second.finish.proportions[BodyShape::Build] = 74;
    second.finish.groom = {2, 4, 3, 1, 0xffffff};
    const auto other = Prefs::newId();
    p.keep(other, second);
    p.choose(other);
    require(p.lookbook.capture(p, L"Original"), "separate design and shelf on the same body");
    p.choose(pet);
    p.save();
    const auto outfit = studioOutfits[7].look(p);
    p.keep(pet, outfit.dressed(custom));
    require(p.lookbook.capture(p, L"Rose café"), "second look");
    p.save();
    const auto readSize = [](const wchar_t *name) {
        DWORD value = 0, n = sizeof value;
        require(RegGetValueW(HKEY_CURRENT_USER, name, L"Size", RRF_RT_REG_DWORD, nullptr, &value, &n) ==
                    ERROR_SUCCESS,
                "read saved size");
        return value;
    };
    require(readSize(preview) == 84 && readSize(sentinel) == previousSize && readSize(earlier) == previousSize &&
                readSize(wild) == previousSize && readSize(prior) == previousSize && readSize(workshop) == previousSize && readSize(faces) == previousSize && readSize(living) == previousSize &&
                readSize(wallpaper) == previousSize && readSize(trail) == previousSize && readSize(undercover) == previousSize &&
                readSize(imprint) == previousSize && readSize(lift) == previousSize && readSize(library106) == previousSize && readSize(drag116) == previousSize &&
                readSize(habitats132) == previousSize &&
                readSize(illustrated) == previousSize && readSize(threeD) == previousSize && readSize(sound) == previousSize &&
                readSize(firstArt) == previousSize && readSize(art) == previousSize && readSize(previous) == previousSize,
            "separate size");
    HKEY normal = nullptr;
    require(RegOpenKeyExW(HKEY_CURRENT_USER, sentinel, 0, KEY_READ, &normal) == ERROR_SUCCESS);
    DWORD children = 0, values = 0;
    const auto info = RegQueryInfoKeyW(normal, nullptr, nullptr, nullptr, &children, nullptr, nullptr,
                                       &values, nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(normal);
    require(info == ERROR_SUCCESS && children == 0 && values == 1, "the regular hive is unchanged");
    auto again = Prefs::load();
    require(again.rhythm == p.rhythm, "restore per-game consent and manual tempo");
    again.rhythm.rules.erase(game);
    again.save();
    require(Prefs::load().rhythm.rules.empty(), "removal clears consent");
    p.rhythm.rules.clear();
    require(again.profile(pet).finish.regions == custom.finish.regions &&
                again.profile(pet).finish.proportions == custom.finish.proportions &&
                again.favoritePets.contains(custom.base) && again.profile(other).finish == second.finish &&
                again.lookbook.forPet(other).size() == 1 &&
                again.lookbook.forPet(other).front().finish == second.finish,
            "separate designs, all pigments and adjustments, catalog favorite");
    require(again.drawing.mode == DrawingMode::Pencil && again.drawing.extra == p.drawing.extra &&
                again.followed.empty(), "independent drawing preferences");
    again.drawing.mode = DrawingMode::Off;
    again.drawing.extra.erase(extra);
    again.save();
    const auto reapplied = Prefs::load().drawing;
    require(reapplied.mode == DrawingMode::Off && reapplied.extra.size() == 1 &&
                !reapplied.extra.contains(extra), "app removal and off mode survive restart");
    std::puts("PASS independent drawing defaults, tool choice, extra app identities and removal");
    require(again.size == 84 && again.playScene == 4 && again.cat == pet &&
                again.called() == L"Cinnamon" && again.favoritePets.contains(L"Honey"),
            "reopen preview settings");
    require(again.routines.minutes == 117 && again.routines.every == 5 &&
                again.routines.favorite == SCTrickWiggle && again.routines.idleTricks &&
                again.dot == p.dot && again.pointerTheme == p.pointerTheme && again.cursorChoice() == 3,
            "Studio settings, original dot and separate cursor-only palette saved");
    again.cursorChoice(2);
    again.save();
    const auto regular = Prefs::load();
    require(regular.cursorChoice() == 2 && regular.desktopPointer() == p.dot &&
                regular.pointerTheme.index == 5 && regular.pointerTheme.size == 14,
            "switching back restores the original pointer and retains theme preferences");
    for (const auto game : roomGames)
        require(again.playRecords.best(game) && again.playRecords.best(game) == p.playRecords.best(game),
                "reopen six records, including perfect zero scores");
    require(again.lookbook.shelves == p.lookbook.shelves && outfit.matches(again) &&
                again.lookbook.forPet(pet).size() == 2, "only named visuals persisted");
    const auto removed = again.lookbook.remove(pet, 0);
    require(bool(removed), "delete a look");
    again.save();
    auto restored = Prefs::load();
    require(restored.lookbook.forPet(pet).size() == 1 && restored.lookbook.restore(*removed),
            "persist deletion and restore in the same session");
    restored.save();
    require(Prefs::load().lookbook.shelves == p.lookbook.shelves, "restored look survives restart");
    auto neutral = restored.profile(pet);
    neutral.finish.regions = {};
    neutral.finish.proportions = {};
    neutral.finish.groom = {};
    restored.keep(pet, neutral);
    restored.save();
    restored = Prefs::load();
    require(restored.profile(pet).finish.regions.empty() &&
                restored.profile(pet).finish.proportions.empty() &&
                restored.profile(pet).finish.groom.empty() &&
                restored.lookbook.shelves == p.lookbook.shelves,
            "reset erases previous preferences without changing saved looks");
    const auto original = restored.lookbook.forPet(pet).front().dressed(restored.profile(pet));
    require(original.finish.regions == custom.finish.regions &&
                original.finish.proportions == custom.finish.proportions &&
                original.finish.groom == custom.finish.groom, "reapply custom body");
    std::puts("PASS grooming, black pigment, theme, reset and per-design look recovery");
    std::puts("PASS 15 regions including black and white, 9 signed adjustments, reset and saved looks");
    restored.remove(pet);
    restored.save();
    restored = Prefs::load();
    require(restored.lookbook.forPet(pet).empty() && restored.lookbook.forPet(other).size() == 1 &&
                restored.profile(other).finish == second.finish && restored.favoritePets.contains(custom.base),
            "deleting one design preserves the other and its template");
    restored.remove(other);
    restored.save();
    std::puts("PASS independent designs and same-named looks on one template, catalog favorite preserved");
    require(Prefs::load().lookbook.shelves.empty(), "forget looks when deleting a custom pet");
    auto &supply = PetSupply::shared();
    const auto file = supply.adjacent();
    require(!file.empty() && !supply.ready(L"Jun"), "starter and local pack");
    int callbacks = 0;
    supply.acquire(L"Jun", {}, updates::Work{}, [&](double done) { callbacks += done == 1; });
    require(callbacks == 1, "acquire from adjacent offline pack");
    require(supply.ready(L"Jun") && updates::isPlain(root / L"Companions" / L"Jun.cat", false),
            "preview library location");
    const auto model = exchange::read(sample.wstring(), SCSpeciesCat);
    require(bool(model.mesh), "imported sample");
    const auto id = Prefs::newId();
    exchange::store(id, model.mesh);
    require(updates::isPlain(root / L"Models" / (id.substr(7) + L".mesh"), false) &&
                bool(exchange::stored(id)),
            "preview model location");
    std::puts("PASS isolated data, desktop and twenty earlier profiles unchanged, 6 records, focus, rotation, "
              "trick, cursor, named looks, deletion, undo, Jun from offline pack and Acorn model.");
    if (all) {
        size_t included = 0, optional = 0;
        for (const auto &entry : supply.entries()) {
            if (entry.included)
                ++included;
            else {
                if (!supply.ready(entry.name))
                    supply.acquire(entry.name, {}, updates::Work{}, [](double) {});
                require(updates::isPlain(root / L"Companions" / (entry.name + L".cat"), false),
                        "offline preview body is inside the isolated folder");
                ++optional;
            }
            require(supply.ready(entry.name), "reopen every local body");
        }
        require(included == 21 && optional == 97 && readSize(sentinel) == previousSize &&
                    readSize(wild) == previousSize && readSize(prior) == previousSize && readSize(workshop) == previousSize && readSize(faces) == previousSize && readSize(living) == previousSize &&
                    readSize(wallpaper) == previousSize && readSize(trail) == previousSize && readSize(undercover) == previousSize &&
                    readSize(imprint) == previousSize && readSize(lift) == previousSize && readSize(library106) == previousSize && readSize(drag116) == previousSize &&
                readSize(habitats132) == previousSize &&
                    readSize(earlier) == previousSize && readSize(illustrated) == previousSize && readSize(threeD) == previousSize && readSize(sound) == previousSize &&
                    readSize(firstArt) == previousSize && readSize(art) == previousSize && readSize(previous) == previousSize,
                "separate full library");
        std::puts("PASS 21 starters and 97 optional pets through the preview offline reader.");
    }
    const auto path = sample.parent_path() / L"Details" / L"Nova.shadowpet";
    const auto bytes = exchange::readBytes(path.wstring());
    auto imported = exchange::importPet(path.wstring(), restored);
    require(imported.pet && restored.living.guest(0, imported.pet, L"Nova", 15, now()), "invite Nova");
    auto &visitor = restored.living.visitors[0];
    visitor.recipe = std::make_shared<PetDraft>(std::move(imported));
    require(restored.living.schedule(0,15,true,now()), "store repeating visit");
    const auto copy = root / L"Visitors" / (visitor.token + L".shadowpet");
    require(updates::isPlain(copy,false), "private visit directory");
    restored.save();
    auto reopened = Prefs::load();
    const auto &nova = reopened.living.visitors[0];
    require(nova.token == visitor.token && nova.repeats() && nova.active(now()) && nova.pet &&
            nova.pet->finish == visitor.pet->finish, "read back the guest and timer in this profile");
    require(reopened.living.dismiss(0) && !updates::fs::exists(copy) &&
            exchange::readBytes(path.wstring()) == bytes, "only private schedule copy removed");
    reopened.save();
    require(Prefs::load().living.visitors[0].id.empty(), "no repeat after dismissal");
    std::puts("PASS isolated return visit, exact design after restart and removal, original intact.");
}
} // namespace

namespace win {
// Exercise the window procedure and swap chains without showing or activating
// either surface. All input is sent directly to these private, hidden windows.
struct PreviewWindowTests {
    static void run() {
        ScratchKey isolate;
        {
            auto practice = Prefs::load();
            auto host = std::make_shared<LivingHost>();
            Front preview(practice, {[] {}, [] {}, [] {}, nullptr, [] {}, host});
            require(preview.wake() && preview.pages->inLiving() && preview.page == Page::Studio &&
                    !host->enabled() && host->status() == LiveHold::Off && !preview.desktop &&
                    !preview.program.updates && !Voice::previewing(), "preview opens silently into the isolated Playroom room");
            preview.pages->turn(Page::Cats);
            preview.pages->openSounds();
            require(preview.pages->inSounds() && !preview.pages->inLiving(), "sound library remains available");
            preview.pages->openTool(Pages::Tool::Living);
            require(preview.pages->inLiving() && !preview.pages->inSounds(), "Living Desktop is still available");
            preview.pages->turn(Page::Cats);
            preview.page = Page::Cats;
            preview.sleep();
            require(preview.wake() && !preview.pages->inLiving() && !host->enabled(),
                    "reopening does not reopen the room or start an overlay");
        }
        Prefs prefs;
        int changed = 0;
        Front f(prefs, {[&] { ++changed; }, [] {}, [] {}, nullptr});
        require(f.wake(), "preview studio");
        const auto routed = [](HWND handle) {
            return (SendMessageW(handle, WM_GETDLGCODE, 0, 0) & DLGC_WANTALLKEYS) != 0;
        };
        f.makeWindow();
        require(f.window.handle && !f.panel.handle && routed(f.window.handle),
                "main window owns its messages before the tray panel exists");
        f.makePanel();
        require(f.window.handle && f.panel.handle && f.window.handle != f.panel.handle &&
                    routed(f.window.handle) && routed(f.panel.handle) && !f.desktop && !f.program.updates,
                "independent preview surfaces");
        f.pages->ui.reduced = true;
        const auto paint = [&](Front::Pane &p) {
            require(!IsWindowVisible(p.handle), "hidden test surface");
            const auto before = f.pictures;
            f.paint(p, true);
            require(bool(p.chain), "create window swap chain");
            require(bool(p.canvas), "wrap window surface");
            require(f.pictures == before + 1 && f.pages && f.pages->isFine(), "draw inside a window");
            if (f.setAccess->window != p.handle || f.setAccess->items.empty()) {
                std::fprintf(stderr, "Frame %llu, page %d, draft %d, controls %zu, access %zu\n",
                             static_cast<unsigned long long>(f.pictures), int(f.pages->page),
                             f.pages->isCustomizing(), f.pages->ui.controls.size(),
                             f.setAccess->items.size());
                throw std::runtime_error("accessibility tree");
            }
        };
        const auto press = [&](Front::Pane &p, Id control) {
            require(f.pages->ui.assist(control, true), "accessible command");
            paint(p);
            paint(p);
        };
        auto &window = f.window;
        auto &panel = f.panel;
        paint(window);
        press(window, id("pause"));
        require(!prefs.enabled && changed, "pause the preview");
        press(window, id("pause"));
        require(prefs.enabled, "resume the preview");
        // Route a wheel report directly through our own hidden window. No
        // pointer movement is needed, including on the horizontal axis.
        f.pages->openMoves();
        paint(window);
        POINT center{window.size.wide / 2, window.size.high / 2};
        require(ClientToScreen(window.handle, &center), "convert practice point");
        for (const UINT axis : {WM_MOUSEWHEEL, WM_MOUSEHWHEEL}) {
            press(window, id("move replay", 0));
            require(f.pages->movePad->demonstrating(), "hidden replay button");
            f.pages->ui.feed({Event::Leave});
            SendMessageW(window.handle, axis, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(center.x, center.y));
            paint(window);
            const auto &input = f.pages->ui.in;
            require(!input.inside && !f.pages->movePad->demonstrating() &&
                        (axis == WM_MOUSEWHEEL ? input.wheel == -100 : input.across == 100),
                    "stationary wheel takes over on either axis");
        }
        press(window, id("move replay", MovePad::roll));
        require(f.pages->movePad->demonstrating(), "start roll");
        f.event(window, WM_ACTIVATE, WA_INACTIVE, 0);
        require(!f.pages->movePad->demonstrating(), "deactivation cancels rehearsal");
        f.pages->turn(Page::Cats);
        paint(window);
        std::puts("PASS both stationary wheel routes and canceled replay in the hidden window");
        f.pages->customize(true);
        paint(window);
        press(window, id("rename pet"));
        wstring expected;
        for (const wchar_t c : wstring(L"River")) {
            expected += c;
            SendMessageW(window.handle, WM_CHAR, c, 0);
            paint(window);
            require(f.pages->portable().profile.nickname == expected, "each typed character reaches the draft");
        }
        SendMessageW(window.handle, WM_KEYDOWN, VK_RETURN, 0);
        paint(window);
        require(f.pages->isCustomizing() && f.pages->portable().profile.nickname == L"River",
                "typed a draft through the window");
        SendMessageW(window.handle, WM_SIZE, SIZE_MINIMIZED, 0);
        f.closedAt = now() - 120;
        const auto still = f.pictures;
        for (int i = 0; i < 20; ++i)
            require(f.tick() > 1000, "no minimized draw deadline");
        require(f.pictures == still && f.pages && f.pages->isCustomizing() &&
                    f.pages->portable().profile.nickname == L"River",
                "suspended window retains its draft past the idle threshold");
        SendMessageW(window.handle, WM_SIZE, SIZE_RESTORED, 0);
        paint(window);
        SendMessageW(window.handle, WM_KEYDOWN, VK_ESCAPE, 0);
        // Closing an editor invalidates its controls and requests the Pets page immediately.
        f.paint(window, true);
        require(f.pages && !f.pages->isCustomizing() && f.pages->ui.wait == 0 &&
                    !f.pages->ui.assist(id("rename pet"), false),
                "discarded controls are no longer actionable");
        paint(window);
        require(!f.pages->isCustomizing() && prefs.called() == L"Shadow", "cancel restored draft");
        f.pages->openTool(Pages::Tool::Focus);
        paint(window);
        press(window, id("start focus"));
        require(f.life->focus.running() && !f.timerLabel().empty(), "start timer from window");
        const auto clockAt = f.life->focus.end;
        SendMessageW(window.handle, WM_SIZE, SIZE_MINIMIZED, 0);
        const auto count = f.pictures;
        const auto wait = f.tick();
        require(wait > 0 && wait <= 60 && f.pictures == count, "minimized timer wakes without drawing");
        f.studioTick(clockAt + .1);
        require(f.life->focus.phase == FocusClock::Done && f.life->performer.empty() &&
                    !f.life->focus.advance(clockAt + 1), "silent hidden completion once");
        SendMessageW(window.handle, WM_SIZE, SIZE_RESTORED, 0);
        paint(window);
        press(window, id("next focus"));
        require(f.life->focus.phase == FocusClock::Break, "optional five minute break");
        press(window, id("end focus"));
        require(!f.life->focus.running() && f.timerLabel().empty(), "stop timer");
        const HMENU menu = CreatePopupMenu();
        f.studioMenu(menu);
        wchar_t label[64]{};
        require(GetMenuItemCount(menu) == 4 && GetMenuStringW(menu, 1, label, 64, MF_BYPOSITION) &&
                    wstring(label)==L"Living Desktop" && GetMenuItemCount(GetSubMenu(menu, 2)) == sc_trick_count(),
                "Living room and manual tray trick choices");
        const auto command = GetMenuItemID(GetSubMenu(menu, 3), 2);
        require(f.studioCommand(command) && f.life->focus.running(), "start from hidden tray menu");
        f.life->focus.reset();
        DestroyMenu(menu);
        f.pages->openTool(Pages::Tool::Living);
        paint(window);
        require(f.pages->inLiving() && !f.program.live, "private room without a desktop permission");
        press(window, id("living member", 1));
        press(window, id("living invite back"));
        press(window, id("living back"));
        require(!f.pages->inLiving() && !f.program.live, "leaving the room keeps desktop mode off");
        for (const auto destination : {Page::Cats, Page::Play, Page::Studio, Page::Settings}) {
            f.pages->turn(destination);
            f.page = destination;
            f.hang();
            paint(panel);
            paint(window);
        }
        f.shown(window, false);
        DestroyWindow(std::exchange(window.handle, nullptr));
        const auto previousPanel = panel.handle;
        f.makeWindow();
        require(previousPanel && panel.handle == previousPanel && window.handle != previousPanel &&
                    routed(panel.handle) && routed(window.handle),
                "reopening the main window preserves both message routes");
        DestroyWindow(std::exchange(window.handle, nullptr));
        std::puts("PASS distinct main and tray input routes, each typed character, close and reopen");
        f.closedAt = now() - 61;
        f.tick();
        require(!f.pages && !f.studio, "closed window releases the render device");
        std::printf("PASS %llu hidden paints, two swap chains, accessibility, Pause and Resume, "
                    "retained draft, tray commands, minimized timer, break and release after close.\n",
                    static_cast<unsigned long long>(f.pictures));
    }
};
} // namespace win

int wmain(int n, wchar_t **args) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try {
        if (n == 2 && !std::wcscmp(args[1], L"--windows"))
            PreviewWindowTests::run();
        else if (n == 2 && !std::wcscmp(args[1], L"--missing-pack")) {
            ScratchKey isolate;
            PetSupply supply(updates::Path(folderOf(thisFile())) / L"OfflineCheck");
            require(supply.adjacent().empty() && !supply.ready(L"Orson"), "use an empty folder");
            bool told = false;
            try {
                supply.acquire(L"Orson", {}, updates::Work{}, [](double) {});
            } catch (const std::exception &e) {
                told = std::string(e.what()).find("Choose pack") != std::string::npos;
            }
            require(told && !supply.ready(L"Orson"), "missing pack needs a local file");
            std::puts("PASS missing pack requests local selection, no network fallback or mutation.");
        } else if (n == 3 || (n == 4 && !std::wcscmp(args[3], L"--all")))
            run(args[1], args[2], n == 4);
        else
            return 2;
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED %s\n", e.what());
        return 1;
    }
}
