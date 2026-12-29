#pragma once
// Win32 pages and exports, drawn into an offscreen render target only.
void contexts(Studio &studio, const fs::path &root, const fs::path &out, bool faces = false) {
    bool requested = false;
    House house = isolated();
    house.customize = [&](bool fresh) { requested = !fresh; };
    const auto full = studio.canvas({924, 624});
    const auto panel = studio.canvas({int(Pages::panelWide), int(Pages::height(Page::Cats))});
    expect(full && panel, "page targets");
    double time = 2;
    const wchar_t *names[] = {L"Eclipse", L"Valentine", L"Stardust", L"Solstice", L"Truffle", L"Sorbet"};
    for (int i = 0; i < 3; ++i) {
        const auto *name = names[i + (faces ? 3 : 0)];
        scope = narrow(name);
        const auto source = faces ? root / L"Faces" / (wstring(name) + L".shadowpet") : workshop(root, name);
        auto recipe = exchange::read(source.wstring(), SCSpeciesCat);
        auto profile = recipe.profile;
        profile.made = 176;
        Prefs prefs;
        prefs.modelDirectory = out.wstring();
        prefs.sound = false;
        const auto key = Prefs::newId();
        prefs.keep(key, profile);
        prefs.choose(key);
        Pages pages(studio, prefs, house);
        const bool dark = profile.base == L"Biscuit";
        pages.ui.reduced = true;
        const auto draw = [&](bool narrow = false) {
            pages.draw(narrow ? *panel : *full, 1., time += .04, narrow ? Where::Panel : Where::Window, dark);
            expect(pages.isFine() && prefs.cat == key && prefs.profile() == profile, "preserve current design");
        };
        const auto path = [&](const wstring &tag) { return out / (wstring(name) + L"-" + tag + L".png"); };
        draw(true);
        draw(true);
        snap(studio, *panel, path(L"tray"));
        requested = false;
        expect(pages.ui.assist(id("customize"), true), "compact Customize command");
        draw(true);
        expect(requested, "switch to main editor for this pet");
        draw();
        pages.customize();
        draw();
        expect(pages.isCustomizing() && pages.portable().profile.finish == profile.finish, "opened same pet");
        expect(pages.ui.assist(id("open creator", 0), true), "main window workshop");
        draw();
        draw();
        snap(studio, *full, path(L"editor"));
        expect(pages.ui.assist(id("work apply"), true), "apply unchanged pet");
        draw();
        draw();
        expect(pages.ui.assist(id("cancel"), true), "dismiss draft");
        draw();
        draw();
        snap(studio, *full, path(L"home"));
        pages.turn(Page::Play);
        draw();
        draw();
        snap(studio, *full, path(L"play"));
        pages.turn(Page::Studio);
        draw();
        draw();
        snap(studio, *full, path(L"studio"));
        pages.openPhoto();
        draw();
        draw();
        snap(studio, *full, path(L"camera"));
        photo::Lens lens;
        for (auto scene : {photo::Meadow, photo::Sticker}) {
            photo::Shot shot;
            shot.scene = scene;
            shot.degrees = scene == photo::Meadow ? -17. : 22.;
            const auto png = lens.png(studio, *recipe.pet, shot);
            expect(png.size() > 3000 && png[0] == 137 && png[1] == 80, "full resolution photo");
            exchange::saveBytes(path(scene == photo::Meadow ? L"postcard" : L"sticker").wstring(),
                                png.data(), png.size(), false);
        }
        std::printf("PASS %s compact to full, home, Play, Studio, photo editor, 2K postcard and 1536 sticker\n",
                    scope.c_str());
    }
}
