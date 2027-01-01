#pragma once
// Offscreen proof of the cursor editor and the actual overlay painter. No
// desktop window, simulated OS input, system cursor or profile is needed.
#include "Pages.hpp"
#include "LivingInkPanel.hpp"
#include "Pointer.hpp"
#include <filesystem>
#include <stdexcept>

namespace win::living_cursor {
struct Trial {
    Studio &studio;
    const std::filesystem::path folder;
    int checks = 0, renders = 0;
    void check(bool ok, const char *label) {
        if (!ok)
            throw std::runtime_error(std::string("Living cursor ") + label);
        ++checks;
    }
    vector<uint8_t> read(Studio::Canvas &canvas) {
        const Size size = canvas.size;
        vector<uint8_t> pixels(size_t(size.wide) * size.high * 4);
        check(studio.read(canvas, size, pixels.data(), size.wide * 4), "readback");
        return pixels;
    }
    void save(Studio::Canvas &canvas, const wstring &name) {
        if (folder.empty())
            return;
        auto bytes = read(canvas);
        const auto png = encode(bytes.data(), canvas.size.wide, canvas.size.high);
        check(!png.empty(), "PNG encoding");
        std::filesystem::create_directories(folder);
        exchange::saveBytes((folder / (name + L".png")).wstring(), png.data(), png.size(), true);
        ++renders;
    }
    void palettes() {
        SavedPalette book;
        book.load(nullptr);
        check(!book.current() && !book.add(0) && !book.erase(), "empty palette library");
        check(!book.create(L"   ", 0) && !book.create(L"Ink", 0x1000000),
              "reject empty names and bad RGB");
        check(book.create(L" Sunset  ", 0x012345) && book.current()->name == L"Sunset",
              "clean palette name");
        check(!book.create(L"SUNSET", 0x112233) && !book.add(0x012345), "reject duplicates");
        check(!book.remove(0x012345) && book.current()->swatches.size() == 1,
              "never persist an empty palette");
        check(book.rename(L"🌙 Evening") && book.current()->name == L"🌙 Evening", "Unicode rename");
        const auto longTitle = wstring(27, L'N') + L"🌸";
        check(book.rename(longTitle + L"x") && book.current()->name == longTitle,
              "28 full characters in a name");
        for (int i = 1; i < SavedPalette::limit; ++i)
            check(book.create(L"Palette " + std::to_wstring(i), 0), "all twelve palettes");
        check(!book.create(L"Overflow", 0) && !book.select(12) && !book.rename(L"Palette 1"),
              "palette bounds");
        for (int n = 0; n < SavedPalette::limit; ++n) {
            book.select(n);
            for (int j = 1; j < SavedPalette::colors; ++j) {
                const auto color = uint32_t(j * 0x10101 + n);
                check(book.add(color) && book.current()->index(color) == j, "preserve swatch order");
            }
            check(!book.add(0xc092e5), "full palette never overwrites another swatch");
        }
        auto encoded = book.encode();
        check(SavedPalette::decode(encoded) == book, "full 12 by 12 palette round trip");
        for (auto n : {size_t(0), size_t(1), size_t(3), size_t(6), encoded.size() - 1})
            check(!SavedPalette::decode(vector<uint8_t>(encoded.begin(), encoded.begin() + n)),
                  "reject truncated data");
        for (int i = 0; i < 5; ++i) {
            auto corrupt = encoded;
            corrupt[i] = 255;
            check(!SavedPalette::decode(corrupt), "reject invalid header, index or length");
        }
        encoded.push_back(0);
        check(!SavedPalette::decode(encoded), "reject trailing data");
        check(book.remove(0) && !book.remove(0) && book.current()->swatches.size() == 11,
              "remove only the chosen swatch");
        while (book.size())
            check(book.erase(), "remove a named palette");
        check(!book.current() && SavedPalette::decode(book.encode()) == book, "empty library persists");
        for (auto v : {0u, 0x123u, 0xff0456u, 0xffffffu})
            check(PalettePicker::rgb(PalettePicker::tone(v)) == v &&
                      PalettePicker::parse(PalettePicker::hex(v)) == v,
                  "exact RGB and hex conversion");
        check(!PalettePicker::parse(L"#FED") && !PalettePicker::parse(L"01234X") &&
                  PalettePicker::parse(L"b0a1fd") == 0xb0a1fd,
              "six hex digits only");
    }

    void state() {
        check(TipTrail::Glow == TipTrail::Comet && TipTrail::Stardust == TipTrail::Stars &&
                  TipTrail::PawPrints == TipTrail::Tracks && TipClick::Stars == TipClick::Spark,
              "legacy style IDs");
        DotStyle dot;
        check(dot.decor.intensity == 75 && !dot.decor.animated() && !dot.decor.ink, "defaults");
        const auto stock = Pointer::picture(32, dot);
        for (int trail = 0; trail < 6; ++trail) {
            for (int click = 0; click < 5; ++click) {
                CursorEffects fx;
                dot.decor.trail = TipTrail(trail);
                dot.decor.click = TipClick(click);
                dot.decor.ink = 0x9c3a72;
                check(Pointer::picture(32, dot) == stock,
                      "decorations cannot move or recolor the actual pointer");
                for (int i = 0; i < 24; ++i)
                    fx.visit({i * 23., 60}, dot, true, i * .04);
                check((fx.tracks() > 0) == (trail != 0) && fx.tracks() <= 12, "bounded trail");
                check((fx.clicks() > 0) == (click != 0) && fx.clicks() <= 3, "bounded click marks");
                check(!fx.visit({529, 60}, dot, false, 1.6) && !fx.tracks() && !fx.clicks(),
                      "all marks expire");
                fx.visit({556, 60}, dot, true, 1.65);
                check(!fx.visit({556, 60}, dot, false, .2), "backward time clears pending marks");
                fx.visit({580, 60}, dot, true, .25);
                fx.stop();
                check(!fx.tracks() && !fx.clicks(), "protection or pause clears all marks");
            }
        }
        for (auto preset : PointerTheme::choices) {
            auto separate = PointerTheme{true}.style();
            separate.apply(preset);
            separate.decor = dot.decor;
            CursorEffects fx;
            check(!fx.visit({0, 0}, separate, true, .1) && !fx.visit({32, 0}, separate, true, .2),
                  "cursor-only themes suppress effects even with a stale overlay request");
        }
        CursorEffects fx;
        fx.visit({0, 0}, dot, true, 0);
        fx.visit({36, 0}, dot, false, .06);
        check(!fx.visit({4000, 3000}, dot, false, .08), "no bridge between displays");
        check(!fx.visit({NAN, 42}, dot, true, .09) && !fx.visit({0, 0}, dot, true, NAN),
              "ignore non-finite inputs");
        fx.visit({20, 30}, dot, true, .11);
        dot.decor.trail = TipTrail::Off;
        dot.decor.click = TipClick::Off;
        check(!fx.visit({20, 30}, dot, true, .12) && !fx.tracks() && !fx.clicks(),
              "off takes effect immediately");
    }
    void room(bool compact) {
        const Size size = compact ? Size{306, 205} : Size{568, 365};
        const double dpi = compact ? 1.5 : 1.;
        const auto canvas = studio.canvas({int(std::ceil(dpi * size.wide)), int(std::ceil(dpi * size.high))});
        check(bool(canvas), "room effect target");
        const Look appearance{{1, .8235, .3412}, compact};
        LivingInkPanel panel;
        Prefs prefs;
        Ui ui(studio);
        int changed = 0;
        auto frame = [&] {
            studio.clear(*canvas, appearance.page());
            ui.begin(*canvas, dpi, 12., appearance);
            panel.draw(ui, prefs, {5., 5., size.wide - 10., size.high - 10.}, compact, [&] { ++changed; });
            check(ui.end(), "room controls rendered");
        };
        frame();
        const auto key = Ui::choiceKey(id("living trail"), 5);
        check(ui.assist(key, true), "room shooting star control");
        frame();
        frame();
        check(changed == 1 && prefs.dot.decor.trail == TipTrail::ShootingStar,
              "room choice applies once");
        bool named = false;
        for (const auto &c : ui.controls)
            if (c.key == key)
                named = c.checked && c.name.find(L"Shooting star") != wstring::npos;
        check(named, "room announces Shooting star in full");
        save(*canvas, compact ? L"Compact-room" : L"Wide-room");
    }
    void paint() {
        auto surface = studio.canvas({256, 128});
        check(bool(surface), "effects canvas");
        Ui ui(studio);
        const auto ink = [&](int i, int intensity, int rgb, Spot origin, bool quiet) {
            DotStyle dot;
            dot.diameter = 14;
            dot.decor.trail = i == 9 ? TipTrail::ShootingStar : i <= 4 ? TipTrail(i) : TipTrail::Off;
            dot.decor.click = i > 4 && i <= 8 ? TipClick(i - 4) : TipClick::Off;
            dot.decor.ink = rgb;
            dot.decor.intensity = intensity;
            CursorEffects fx;
            const auto p = [&](int j) {
                return origin + Spot{40. + 10 * j, 72. + (j % 6 < 3 ? -5. : 5.)};
            };
            for (int j = 0; j <= 16; ++j)
                fx.visit(p(j), dot, j == 13, 10 + j * .02);
            studio.clear(*surface);
            ui.reduced = quiet;
            ui.begin(*surface, 1, 10.32, {});
            fx.draw(ui, origin, p(16), 10.32);
            check(ui.end(), "draw marks");
            return read(*surface);
        };
        const auto alpha = [](const vector<uint8_t> &pixels) {
            uint64_t sum = 0;
            for (size_t i = 3; i < pixels.size(); i += 4)
                sum += pixels[i];
            return sum;
        };
        for (int i = 1; i <= 9; ++i) {
            const auto strong = ink(i, 100, 0xf06339, {}, false);
            const auto soft = ink(i, 25, 0xf06339, {}, false);
            check(alpha(strong) > alpha(soft) && alpha(soft) > 0, "intensity reaches each effect");
            check(strong != ink(i, 100, 0x2abfc8, {}, false), "custom ink reaches every mark");
            check(strong == ink(i, 100, 0xf06339, {-1632, 224}, false),
                  "local and negative desktop origins match");
            check(alpha(ink(i, 100, 0xf06339, {}, true)) == 0, "reduced motion leaves the canvas empty");
        }
        DotStyle falling;
        falling.decor.trail = TipTrail::ShootingStar;
        CursorEffects meteor;
        meteor.visit({105, 20}, falling, false, 10);
        meteor.visit({105, 80}, falling, false, 10.02);
        const auto fall = [&](double age) {
            studio.clear(*surface);
            ui.reduced = false;
            ui.begin(*surface, 1, 10.02 + age, {});
            meteor.draw(ui, {}, {105, 80}, 10.02 + age);
            check(ui.end(), "shooting star pass");
            const auto px = read(*surface);
            for (int y = -3; y <= 3; ++y)
                for (int x = -3; x <= 3; ++x)
                    check(!px[4 * ((80 + y) * 256 + 105 + x) + 3], "keep the click target clear");
            return alpha(px);
        };
        const auto initial = fall(0), mid = fall(.19);
        check(initial > mid && mid > 0 && !fall(.39), "shooting star settles and fades");
        check(!meteor.visit({500, -300}, falling, false, 10.42) && !meteor.tracks(),
              "no shooting star bridge across displays");
        if (folder.empty()) return;
        auto strip = studio.canvas({960, 300});
        check(bool(strip), "shooting star comparison");
        studio.clear(*strip);
        ui.begin(*strip, 2, 2., {});
        for (int i = 0; i < 4; ++i) {
            DotStyle style;
            style.decor.trail = TipTrail::ShootingStar;
            style.decor.ink = i % 2 ? 0x35dece : 0xffbe31;
            style.decor.intensity = 100;
            const int col = i % 2, row = i / 2;
            ui.fill({240. * col, 75. * row, 240, 75}, col ? Colour{.94f, .95f, .98f} : Colour{.09f, .07f, .15f});
            const Spot end{184. + 240 * col, 40. + 75 * row};
            CursorEffects path;
            for (int j = 0; j <= 14; ++j)
                path.visit(end - Spot{10. * (14-j), (col ? 2. : -2.) * (14-j)}, style, false, 1. + j / 60.);
            path.draw(ui, {}, end, 1. + 14. / 60. + row * .16);
            ui.place(tipArt(ui, style), end);
        }
        check(ui.end(), "shooting star proof");
        save(*strip, L"Shooting-star");
        auto sheet = studio.canvas({1232, 720});
        check(bool(sheet), "effect comparison canvas");
        ui.reduced = false;
        ui.begin(*sheet, 2, 11, {});
        constexpr const wchar_t *titles[] = {L"Glow",   L"Stardust", L"Paw prints", L"Ribbon",
                                             L"Ripple", L"Stars",    L"Hearts",     L"Paw"};
        constexpr unsigned colors[] = {0x1db7cb, 0xffbd43, 0xee6291, 0x9b7bef};
        for (int row = 0; row < 4; ++row) {
            for (int side = 0; side < 2; ++side) {
                ui.look = Look{{1., .76, .38}, side == 1};
                const double x = 308. * side, y = 90. * row;
                ui.fill({x, y, 308, 90}, ui.look.card());
                ui.words(titles[row], {x + 20, y + 4, 180, 19}, {12, 720}, ui.look.ink());
                ui.words(titles[row + 4], {x + 208, y + 4, 90, 19}, {12, 720}, ui.look.ink(),
                         Side::Middle);
                ui.fill({x + 201, y + 10, 1, 70}, ui.look.ink(.11));
                DotStyle dot;
                dot.diameter = 15;
                dot.inner = colors[row];
                dot.decor.intensity = 100;
                dot.decor.trail = TipTrail(row + 1);
                const auto point = [&](int n) {
                    return Spot{x + 24 + n * 10., y + 55 + 12 * std::sin(n * .45)};
                };
                CursorEffects path, pulse;
                for (int i = 0; i <= 16; ++i)
                    path.visit(point(i), dot, false, 10. + i / 60.);
                path.draw(ui, {}, point(16), 10. + 16. / 60.);
                const auto tip = tipArt(ui, dot);
                ui.place(tip, point(16));
                dot.decor.trail = TipTrail::Off;
                dot.decor.click = TipClick(row + 1);
                const Spot at{x + 253, y + 57};
                pulse.visit(at, dot, true, 10.);
                pulse.draw(ui, {}, at, 10.14);
                ui.place(tip, at);
            }
        }
        check(ui.end(), "effect comparison rendering");
        save(*sheet, L"Trail-and-click-effects");
    }

    void storage() {
        // The test executable already redirects HKCU to a fresh test hive.
        // Take a second one-time volatile key to avoid affecting another case.
        struct Key {
            HKEY key{};
            wchar_t name[40]{};
            DWORD disposition = 0;
            ~Key() {
                if (key)
                    RegCloseKey(key);
                if (disposition == REG_CREATED_NEW_KEY)
                    RegDeleteKeyW(HKEY_CURRENT_USER, name);
            }
        } temporary;
        GUID id{};
        check(SUCCEEDED(CoCreateGuid(&id)) && StringFromGUID2(id, temporary.name, 40) > 0,
              "volatile key name");
        check(RegCreateKeyExW(HKEY_CURRENT_USER, temporary.name, 0, nullptr, REG_OPTION_VOLATILE,
                              KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr, &temporary.key,
                              &temporary.disposition) == ERROR_SUCCESS &&
                  temporary.disposition == REG_CREATED_NEW_KEY,
              "private test key");
        const auto root = temporary.key;
        const auto put = [&](const wchar_t *name, DWORD value) {
            check(RegSetValueExW(root, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&value),
                                 sizeof value) == ERROR_SUCCESS,
                  "write fixture value");
        };
        CursorDecor fresh;
        fresh.load(root);
        check(fresh == CursorDecor{}, "new profile is off");
        put(L"DotTrail", 2);
        put(L"DotClick", 3);
        fresh.load(root);
        check(fresh.trail == TipTrail::Stardust && fresh.click == TipClick::Hearts,
              "read legacy choices");
        for (int i = 0; i < 30; ++i) {
            CursorDecor chosen;
            chosen.trail = TipTrail(i % 6);
            chosen.click = TipClick(i / 6);
            chosen.intensity = i == 29 ? 100 : 25 + 2 * i;
            if (i % 3)
                chosen.ink = i == 1 ? 0u : 0xc0ffeeu;
            chosen.save(root);
            CursorDecor read;
            read.load(root);
            check(read == chosen, "round-trip effects in isolated settings");
        }
        put(L"DotTrail", 700);
        put(L"DotClick", 800);
        put(L"DotEffectInk.v1", 0xff000000u);
        put(L"DotIntensity.v1", 0);
        fresh.load(root);
        check(fresh == CursorDecor{}, "bad effects values fall back safely");
        SavedPalette p;
        p.create(L"Peach", 0xff8248);
        p.add(0xffffff);
        p.create(L"Nuit 🐾", 0x102347);
        p.select(0);
        p.save(root);
        SavedPalette reopened;
        reopened.load(root);
        check(reopened == p, "palette names, selection and colors survive reopen");
        p.erase();
        p.erase();
        p.save(root);
        reopened.load(root);
        check(!reopened.current(), "explicit removal persists");
    }

    void editor(bool panel, bool dark) {
        const Size bounds = panel ? Size{380, 616} : Size{762, 500};
        const double dpi = panel ? (dark ? 1.5 : 1.) : (dark ? 1.25 : 1.);
        auto image =
            studio.canvas({int(std::lround(bounds.wide * dpi)), int(std::lround(bounds.high * dpi))});
        check(bool(image), "settings canvas");
        int changed = 0;
        House home;
        home.preview = true;
        home.changed = [&] { ++changed; };
        Prefs prefs;
        Pages pages(studio, prefs, home);
        pages.turn(Page::Settings);
        pages.stylesTab();
        auto &ui = pages.ui;
        ui.reduced = false;
        const auto title = wstring(panel ? L"Panel" : L"Window") + (dark ? L"-Dark-" : L"-Light-");
        double clock = 100;
        const auto frame = [&] {
            pages.draw(*image, dpi, clock, panel ? Where::Panel : Where::Window, dark);
            clock += 1. / 60;
            check(pages.isFine(), "render settings");
        };
        const auto find = [&](Id key) {
            for (const auto &control : ui.controls)
                if (control.key == key) {
                    const auto b = control.box;
                    check(!control.name.empty() && b.x >= 0 && b.y >= 54 && b.w > 0 && b.h > 0 &&
                              b.right() <= bounds.wide + .5 &&
                              b.bottom() <= bounds.high - (panel ? 65 : 0) + .5,
                          "named control fits its surface");
                    return control;
                }
            throw std::runtime_error("missing cursor control " + std::to_string(key));
        };
        const auto invoke = [&](Id key) {
            check(find(key).enabled && ui.assist(key, true), "accessible input");
            frame();
            frame();
        };
        const auto key = [&](UINT key, bool ctrl = false) {
            Event event{Event::Key};
            event.key = key;
            event.control = ctrl;
            ui.feed(event);
            frame();
            frame();
        };
        const auto type = [&](const wstring &text) {
            for (auto c : text) {
                Event event{Event::Letter};
                event.key = c;
                ui.feed(event);
                frame();
            }
            frame();
        };
        const auto click = [&](Spot at) {
            for (auto action : {Event::Move, Event::Down, Event::Up}) {
                ui.feed({action, at, SCPrimary});
                frame();
            }
            frame();
        };
        frame();
        for (const char *label : {"tip shape", "tip palette", "tip motion", "tip trail", "tip click"}) {
            ui.focusKey(id(label));
            key(VK_RIGHT);
        }
        check(prefs.dot.decor == CursorDecor{TipShape::Diamond, TipMotion::Pulse, TipTrail::Comet,
                                             TipClick::Ripple} &&
                  prefs.dot.inner == tipColors[1].core,
              "legacy keyboard path");
        for (const auto *group : {"tip trail", "tip click"}) {
            double end = 0;
            for (int i = 0; i < (id(group) == id("tip trail") ? 6 : 5); ++i) {
                const auto c = find(Ui::choiceKey(id(group), i));
                check(c.box.x >= end && c.box.w > 25 && c.enabled && c.group == id(group),
                      "effect row geometry");
                end = c.box.right();
            }
        }
        invoke(Ui::choiceKey(id("tip trail"), 4));
        invoke(Ui::choiceKey(id("tip click"), 4));
        check(prefs.dot.decor.trail == TipTrail::Ribbon && prefs.dot.decor.click == TipClick::Paw,
              "new choices by assist");
        invoke(Ui::choiceKey(id("tip trail"), 5));
        check(prefs.dot.decor.trail == TipTrail::ShootingStar, "Shooting star by assist");
        ui.focusKey(id("effect intensity"));
        key(VK_LEFT);
        check(prefs.dot.decor.intensity == 74, "keyboard intensity");
        const auto slider = find(id("effect intensity")).box;
        click({slider.right() - 2, slider.middle().y});
        check(prefs.dot.decor.intensity == 100 && changed > 0, "pointer intensity");
        click(find(id("effect ink")).box.middle());
        const auto enterHex = [&](const wstring &text) {
            ui.focusKey(id("palette hex"));
            key('A', true);
            type(text);
        };
        enterHex(L"#aa33dd");
        check(prefs.dot.decor.ink == 0xaa33dd && prefs.dot.inner == tipColors[1].core,
              "custom ink is independent");
        enterHex(L"Invalid");
        check(!find(id("save swatch")).enabled && prefs.dot.decor.ink == 0xaa33dd,
              "invalid RGB never applied");
        enterHex(L"#fa6281");
        invoke(id("palette new"));
        type(L"Petals");
        key(VK_RETURN);
        check(prefs.swatches.current() && prefs.swatches.current()->name == L"Petals" &&
                  prefs.swatches.current()->index(0xfa6281) == 0,
              "first named palette");
        enterHex(L"71cae5");
        invoke(id("save swatch"));
        check(prefs.swatches.current()->index(0x71cae5) == 1, "add exact swatch");
        ui.focusKey(id("saved swatches"));
        key(VK_LEFT);
        check(prefs.dot.decor.ink == 0xfa6281, "keyboard recall");
        for (auto color : {0xff8c44, 0xffc377, 0xffebaf, 0xdcd98e, 0x69c28c, 0x1d827a, 0x4c87ce,
                           0x7269b1, 0xb186ca, 0x894777})
            prefs.swatches.add(color);
        frame();
        save(*image, title + L"Saved-colors");
        invoke(Ui::choiceKey(id("saved swatches"), 11));
        check(prefs.dot.decor.ink == 0x894777, "last swatch accessible");
        invoke(id("palette new"));
        type(L"Garden");
        invoke(id("palette confirm"));
        invoke(id("palette library"));
        invoke(id("palette rename"));
        key('A', true);
        type(L"Berry");
        key(VK_RETURN);
        check(prefs.swatches.current()->name == L"Berry" && prefs.swatches.size() == 2,
              "rename palette");
        invoke(id("palette library"));
        invoke(id("palette delete"));
        key(VK_ESCAPE);
        check(prefs.swatches.size() == 2 && pages.editing, "cancel palette deletion");
        if (dark && panel) {
            for (int i = 2; i < 12; ++i) {
                prefs.swatches.create(i == 2 ? L"Mist over the morning garden"
                                             : L"Blossom " + std::to_wstring(i),
                                      0xff7740 + 9 * i);
                for (int j = 1; j <= i; ++j)
                    prefs.swatches.add(0x60578f + 0x0b0904 * j);
            }
            prefs.swatches.select(1);
            frame();
            check(!find(id("palette new")).enabled && find(id("palette choose", 11)).enabled,
                  "full library retains every named set");
            save(*image, title + L"Palettes");
        }
        ui.focusKey(id("palette choose", 1));
        key(VK_LEFT);
        key(VK_RETURN);
        check(prefs.swatches.selected() == 0, "palette keyboard switch");
        invoke(Ui::choiceKey(id("saved swatches"), 0));
        const auto remembered = prefs.swatches;
        key(VK_ESCAPE);
        check(pages.editing && prefs.dot.decor.ink == 0xfa6281 && prefs.swatches.selected() == 0,
              "Escape closes just the picker");
        const auto sample = find(id("cursor demo")).box;
        for (int j = 0; j <= 14; ++j) {
            const Spot at{sample.x + 25 + j * (sample.w - 80) / 14,
                          sample.middle().y + 14 * std::sin(j * .5)};
            ui.feed({Event::Move, at});
            frame();
        }
        click(ui.in.at);
        for (int i = 0; i < 4; ++i)
            frame();
        save(*image, title + L"Cursor");
        const auto decorated = prefs.dot;
        ui.reduced = true;
        frame();
        check(prefs.dot == decorated, "reduced motion saves the same style");
        invoke(id("effect match"));
        check(!prefs.dot.decor.ink && prefs.dot.inner == tipColors[1].core, "return to dot color");
        invoke(Ui::choiceKey(id("cursor type"), 0));
        invoke(id("well", 12));
        invoke(Ui::choiceKey(id("saved swatches"), 8));
        key(VK_ESCAPE);
        check(prefs.dot.inner == 0x4c87ce && prefs.swatches == remembered,
              "palette works in original Dot editor");
        invoke(Ui::choiceKey(id("cursor type"), 3));
        invoke(id("dot reset"));
        check(prefs.dot.decor == CursorDecor{} && !prefs.dot.inner && prefs.swatches == remembered,
              "reset preserves the palette library");
        key(VK_ESCAPE);
        check(!pages.editing && pages.page == Page::Settings, "Escape returns to settings");
    }
};
} // namespace win::living_cursor
namespace win {
inline void livingCursorChecks(Studio &studio, const wstring &folder) {
    living_cursor::Trial test{studio, folder};
    test.palettes();
    test.storage();
    test.state();
    test.paint();
    test.room(true);
    test.room(false);
    for (bool panel : {false, true})
        for (bool dark : {false, true})
            test.editor(panel, dark);
    std::printf("PASS %d cursor checks, 30 combinations, 9 painted effects, 12 palettes x 12 colors, "
                "both layouts and themes, %d images\n",
                test.checks, test.renders);
}
} // namespace win
