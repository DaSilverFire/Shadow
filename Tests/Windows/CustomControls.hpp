#pragma once
// Included by Custom.cpp. Exercise the actual editor on a private target.
// Events are passed to the page, never to the OS input queue.
void controls(Studio &studio, const fs::path &creator, const fs::path &out) {
    for (int trial = 0; trial < 4; ++trial) {
        const auto *name = samples[trial];
        scope = narrow(name);
        const Size size = trial == 0   ? Size{762, 500}
                          : trial == 1 ? Size{862, 541}
                          : trial == 2 ? Size{1152, 720}
                                       : Size{762, 880};
        const double scale = trial == 1 ? 1.25 : trial == 3 ? 1.5 : 1.;
        const Size actual{int(std::lround(size.wide * scale)), int(std::lround(size.high * scale))};
        auto canvas = studio.canvas(actual);
        expect(bool(canvas), "page texture");
        auto p = exchange::read(recipe(creator, name).wstring(), SCSpeciesCat);
        const auto before = p.profile;
        House house;
        house.preview = true;
        house.issue = [](const wstring &message) { throw std::runtime_error(narrow(message)); };
        Prefs prefs;
        Pages pages(studio, prefs, house);
        Ui &ui = pages.ui;
        ui.reduced = trial != 1;
        pages.imported(std::move(p));
        bool night = trial == 1 || trial == 2;
        double time = 5;
        const auto frame = [&] {
            pages.draw(*canvas, scale, time += .04, Where::Window, night);
            expect(pages.isFine(), "render page");
            std::set<Id> keys;
            for (const auto &c : ui.controls) {
                if (!c.enabled)
                    continue;
                if (c.box.x < -.6 || c.box.y < -.6 || c.box.right() > size.wide + .7 ||
                    c.box.bottom() > size.high + .7 || c.box.w <= 0 || c.box.h <= 0 || c.name.empty() ||
                    !keys.insert(c.key).second)
                    throw std::runtime_error(scope + " control out of bounds, unnamed or duplicate " +
                                             narrow(c.name));
            }
        };
        const auto find = [&](Id key) {
            for (const auto &c : ui.controls)
                if (c.key == key && c.enabled)
                    return c;
            throw std::runtime_error(scope + " missing control " + std::to_string(key));
        };
        const auto use = [&](Id key) {
            (void)find(key);
            expect(ui.assist(key, true), "control invocation");
            frame();
        };
        const auto click = [&](Id key) {
            const auto pt = find(key).box.middle();
            ui.feed({Event::Down, pt, SCPrimary});
            ui.feed({Event::Up, pt, SCPrimary});
            frame();
            frame();
        };
        const auto sheet = [&](const wchar_t *tab) {
            for (const auto &c : ui.controls)
                if (c.group == id("sheets") && c.name == tab) {
                    const Id key = c.key;
                    click(key);
                    expect(find(key).enabled, "editor section");
                    return;
                }
            throw std::runtime_error(scope + " missing section " + narrow(tab));
        };
        const auto press = [&](UINT code) {
            Event key{Event::Key};
            key.key = code;
            ui.feed(key);
            frame();
        };
        const auto finish = [&] { return pages.portable().profile.finish; };
        const auto image = [&](const wchar_t *suffix) {
            frame();
            shot(studio, *canvas, out, wstring(name) + L"-" + suffix);
        };
        frame();
        expect(pages.isCustomizing() && pages.portable().profile == before, "imported draft");
        sheet(L"Shape");
        image(L"shape");
        if (!trial) {
            scope = "keyboard and pointer on Shape";
            use(Ui::choiceKey(id("build presets"), 0));
            expect(finish().proportions[BodyShape::Build] == -100, "slim");
            press(VK_RIGHT);
            expect(finish().proportions[BodyShape::Build] == 0, "original");
            click(Ui::choiceKey(id("build presets"), 2));
            expect(finish().proportions[BodyShape::Build] == 100, "chunky");
            frame();
            use(id("reset body"));
            expect(finish().proportions.empty() && finish().regions == before.finish.regions,
                   "changing body never resets pigments");
            for (int j = 0; j < BodyShape::Count; ++j) {
                scope = std::string("adjust ") + BodyShape::keys[j];
                const Id slider = id("body adjustment", j);
                ui.focusKey(slider);
                press(VK_RIGHT);
                frame();
                expect(find(slider).role == Ui::Role::Slider && finish().proportions[j] == 2,
                       "keyboard adjustment and scroll into view");
            }
            image(L"sliders");
            const auto slider = find(id("body adjustment", BodyShape::Ears)).box;
            ui.feed({Event::Down, slider.middle(), SCPrimary});
            ui.feed({Event::Move, {slider.x - 7, slider.middle().y}});
            ui.feed({Event::Up, {slider.x - 7, slider.middle().y}, SCPrimary});
            frame();
            frame();
            expect(finish().proportions[BodyShape::Ears] == -100, "pointer clamps at left end");
            click(id("reset adjustment", BodyShape::Ears));
            expect(!finish().proportions[BodyShape::Ears] && finish().proportions[BodyShape::Head] == 2,
                   "reset one adjustment only");
            press(VK_HOME);
            click(id("jump shape", 0));
            frame();
            scope = "fluff and illustrated features";
            ui.focusKey(id("fluff"));
            press(VK_RIGHT);
            expect(finish().groom.fluff == 2, "fluff slider");
            for (int n = 0; n < 5; ++n) frame();
            click(Ui::choiceKey(id("head"), 6));
            expect(finish().groom.head == 4 && !finish().face, "heart head");
            image(L"features");
            ui.focusKey(id("tail"));
            frame();
            frame();
            click(Ui::choiceKey(id("tail"), 4));
            expect(finish().groom.tail == 1 && !finish().tail, "fan tail");
            press(VK_LEFT);
            expect(!finish().groom.tail && finish().tail == Finish::Brush, "classic choice replaces new tail");
            press(VK_RIGHT);
            ui.focusKey(id("coat pattern"));
            for (int n = 0; n < 6; ++n) frame();
            click(Ui::choiceKey(id("coat pattern"), 2));
            expect(finish().groom.pattern == 2, "rosettes");
            image(L"patterns");
            press(VK_END);
            frame();
            click(Ui::choiceKey(id("ears"), 2));
            expect(finish().ears == Finish::Tall, "classic features still reachable");
            ui.focusKey(id("jump shape", 1));
            frame();
            frame();
            use(id("jump shape", 1));
            frame();
            expect(find(id("body adjustment", 0)).enabled, "return to body shape");
        }
        scope = narrow(name) + " colors";
        sheet(L"Colors");
        image(L"colors");
        if (!trial) {
            for (int j = 0; j < FurColors::Count; ++j) {
                scope = std::string("dye ") + FurColors::keys[j];
                const Id dye = id("dye", 32 + j);
                ui.focusKey(dye);
                frame();
                frame();
                auto expected = finish().regions;
                expected[j] = j == FurColors::Nose || j == FurColors::InnerEars ? 0xc6a6fb : 0xf1b051;
                use(Ui::choiceKey(dye, 5));
                expect(finish().regions == expected, "swatch confined to the chosen region");
            }
            image(L"tail");
            press(VK_END);
            expect(find(id("well", 4)).enabled, "room color visible at end");
            const auto here = find(id("well", 4)).box.middle();
            ui.feed({Event::Move, here});
            ui.feed({Event::Wheel, here, 0, 1, -1600.});
            frame();
            expect(find(id("well", 0)).enabled, "wheel returns to base color");
            press(VK_NEXT);
            frame();
            expect(find(id("well", 1)).enabled, "page down to eyes");
            click(id("two eyes"));
            expect(finish().otherEye.has_value(), "independent eyes");
            frame();
            use(id("reset color group", 2));
            expect(!finish().otherEye && !finish().eyes, "reset affected group");
            expect(finish().regions[FurColors::Head] == 0xf1b051, "keep adjacent colors");
            press(VK_PRIOR);
            frame();
        }
        scope = narrow(name) + " paw pads";
        const auto paws = Ui::choiceKey(id("preview paws"), 1);
        const auto down = Ui::choiceKey(id("preview paws"), 0);
        use(paws);
        if (!ui.reduced) {
            expect(pages.pawPreview() > 0 && pages.pawPreview() < .1, "start lift");
            for (int i = 2; i <= 14; ++i) {
                frame();
                expect(std::abs(pages.pawPreview() - i / 14.) < .001, "0.56 second lift");
            }
        }
        frame();
        expect(pages.pawPreview() == 1., "lift and hold");
        const auto pigments = finish().regions;
        click(Ui::choiceKey(id("dye", 3), 2));
        expect(finish().beans == 0xf3736b && pages.pawPreview() == 1. && finish().regions == pigments,
               "recolor toe beans in place");
        image(L"paws");
        use(id("turn right"));
        expect(pages.pawPreview() == 1., "stay raised when turning");
        use(down);
        if (!ui.reduced) {
            for (int i = 1; i <= 9; ++i) {
                expect(std::abs(pages.pawPreview() - (1. - i / 9.)) < .001, "0.36 second return");
                frame();
            }
            use(id("still"));
            use(paws);
            expect(pages.pawPreview() == 1., "paused instant paw pose");
            use(down);
        }
        expect(pages.pawPreview() == 0., "return from paw view");
        const auto edited = pages.portable().profile;
        expect(prefs.cat == L"Shadow" && prefs.made().empty(), "draft leaves active pet alone");
        use(id("done tailoring"));
        expect(!pages.isCustomizing() && prefs.profile().finish == edited.finish &&
                   prefs.profile().nickname == before.nickname &&
                   prefs.profile().movement == before.movement,
               "create custom pet");
        const auto saved = prefs.cat;
        const auto file = out / (wstring(name) + L"-edit.shadowpet");
        const auto reopened = pages.portable();
        exchange::write(file.wstring(), reopened.profile, {});
        expect(exchange::read(file.wstring(), SCSpeciesCat).profile.finish == edited.finish,
               "share edits");
        pages.customize(false, true);
        frame();
        expect(pages.portable().profile.finish == edited.finish, "make a copy");
        use(id("start over"));
        expect(finish().regions.empty() && finish().proportions.empty() &&
                   finish().groom.empty(), "reset draft");
        press(VK_ESCAPE);
        expect(!pages.isCustomizing() && prefs.cat == saved && prefs.profile().finish == edited.finish,
               "discard leaves saved pet unchanged");
        if (!trial) {
            frame();
            const auto heart = id("quick favorite");
            expect(find(heart).name.find(before.base + L" (base pet)") != wstring::npos,
                   "heart identifies the underlying pet");
            use(heart);
            expect(prefs.favoritePets.contains(before.base) && !prefs.favoritePets.contains(saved) &&
                       prefs.cat == saved && prefs.profile().finish == edited.finish,
                   "catalog favorite keeps the custom appearance intact");
        }
        std::printf("PASS %s Windows editor at %dx%d scale %.2f, save, share, copy and cancel\n",
                    narrow(name).c_str(), size.wide, size.high, scale);
    }
    House house;
    house.preview = true;
    Prefs prefs;
    Pages pages(studio, prefs, house);
    pages.imported(exchange::read((creator / L"Acorn.glb").wstring(), SCSpeciesCat));
    auto canvas = studio.canvas({862, 541});
    expect(bool(canvas), "imported pet texture");
    pages.draw(*canvas, 1, 10, Where::Window, false);
    expect(pages.isCustomizing() && pages.isFine(), "imported pet");
    for (const auto &c : pages.ui.controls)
        if (c.group == id("sheets"))
            expect(c.name != L"Colors" && c.name != L"Shape", "import keeps original materials");
    shot(studio, *canvas, out, L"Acorn-import");
    std::puts("PASS imported geometry hides unsupported controls");
}
