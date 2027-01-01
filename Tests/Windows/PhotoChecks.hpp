#pragma once
// Exercise the real offscreen editor and stop at the PhotoOutput boundary.
// No desktop, file dialog, clipboard, preferences or public library access.
#include "PhotoBooth.hpp"
#include "PetFiles.hpp"
#include "PhotoDelivery.hpp"
#include "Letters.hpp"
#include <set>
#include <stdexcept>

inline void photoChecks(Studio &studio, const wstring &folder = L"", const wstring &acorn = L"") {
    int checks = 0, exports = 0, frames = 0;
    const auto require = [&](bool ok, const char *message) {
        if (!ok)
            throw std::runtime_error(std::string("photo studio: ") + message);
        ++checks;
    };
    const auto pixels = [&](const photo::Image &image) {
        require(image && image->page, "offscreen surface unavailable");
        const auto size = image->size;
        vector<uint8_t> data(size_t(size.wide) * size.high * 4);
        require(studio.read(*image, size, data.data(), size.wide * 4), "image readback failed");
        return data;
    };
    if (!folder.empty())
        require(CreateDirectoryW(folder.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS,
                "create isolated output directory");
    const auto save = [&](const wstring &stem, const vector<uint8_t> &data) {
        if (folder.empty())
            return;
        const auto path = folder + L"\\" + stem + L".png";
        require(!data.empty(), "encode QA sample");
        auto *file = _wfopen(path.c_str(), L"wb");
        require(file != nullptr, "open QA sample");
        const auto n = std::fwrite(data.data(), 1, data.size(), file);
        require(std::fclose(file) == 0 && n == data.size(), "save QA sample");
    };
    const auto record = [&](const wstring &stem, const photo::Image &image, int trimTop = 0) {
        if (!folder.empty()) {
            const auto data = pixels(image);
            save(stem, win::encode(data.data() + 4 * image->size.wide * trimTop, image->size.wide,
                                   image->size.high - trimTop));
        }
    };
    const auto checkImage = [&](const vector<uint8_t> &p, Size size, bool sticker) {
        require(p.size() == size_t(size.wide) * size.high * 4, "image byte count");
        size_t opaque = 0, empty = 0, rim = 0, edge = 0, ink = 0;
        for (int y = 0; y < size.high; ++y)
            for (int x = 0; x < size.wide; ++x) {
                const auto *v = p.data() + 4 * (y * size.wide + x);
                if (v[3] == 255) {
                    ++opaque;
                    rim += v[0] >= 245 && v[1] >= 250 && v[2] >= 252;
                    ink += v[1] < 155;
                } else if (!v[3])
                    ++empty;
                if (v[3] && (x < 3 || y < 3 || x >= size.wide - 3 || y >= size.high - 3))
                    ++edge;
            }
        const size_t area = size_t(size.wide) * size.high;
        if (sticker) {
            require(empty > area / 5 && !edge, "sticker cutout clipped or checkerboard printed");
            require(opaque > area / 50 && rim > area / 500, "subject and die-cut paper edge");
        } else
            require(opaque == area, "opaque print including paper margins");
        require(ink > area / 100, "missing pet or empty render");
    };

    const auto *entry = CatFile::named(L"Shadow");
    const auto base = entry ? entry->open() : nullptr;
    require(base && base->name == L"Shadow", "built-in Shadow unavailable");
    const auto original = base->finish;
    Finish clothes = original;
    clothes.hat = Hat::wizard;
    clothes.wear = Wear::scarf;
    clothes.fabric = 0xee8950;
    const auto pet = dressed(base, clothes);
    require(pet && pet->serial != base->serial && pet->finish == clothes, "independent wardrobe");
    photo::Shot shot;
    shot.caption = L" \tUnder the stars\n ";
    require(shot.inscription() == L"Under the stars", "caption trim");
    shot.caption = wstring(31, L'a') + L"🐈‍⬛!";
    require(shot.inscription() == wstring(31, L'a') + L"🐈‍⬛", "32 complete graphemes");
    const auto filename = shot.filename(L"..\\folder/name:>x?.");
    require(filename.find_first_of(L"<>:\"/\\|?*") == wstring::npos &&
                filename.ends_with(L"Moonrise.png"),
            "safe export basename");
    shot.caption = L"Shadow";
    shot.scene = photo::Sticker;
    require(shot.inscription().empty(), "transparent sticker hides the caption");
    shot.size = 1;
    photo::Lens lens;
    std::set<int> clips, tricks;
    const auto &all = photo::poses();
    Ui sheet(studio);
    const auto canvas = [&](Size size, Colour color) -> photo::Image {
        if (folder.empty())
            return {};
        const auto surface = studio.canvas(size);
        require(surface && surface->page, "create proof sheet");
        studio.clear(*surface, color);
        return surface;
    };
    const auto poseSheet = [&](const CatRef &dog) {
        const auto proofs = canvas({1280, 182 * ((int(all.size()) + 7) / 8)}, {.25f, .23f, .32f});
        for (int i = 0; i < int(all.size()); ++i) {
            shot.choose(i);
            shot.degrees = dog ? -18 : (i % 5 - 2) * 45;
            const auto &pose = shot.choice();
            const auto &model = dog ? *dog : (i % 2 ? *pet : *base);
            if (!dog)
                require(pose.trick ? tricks.insert(pose.trick).second : clips.insert(pose.clip).second,
                        "duplicate pose");
            const auto label = pose.title(model);
            require(shot.phase >= 0 && shot.phase <= 1 && !label.empty(), "pose title or moment");
            const auto preview = lens.preview(studio, model, shot);
            const auto data = pixels(preview);
            require(preview->size == Size{576, 576}, "sticker proof resolution");
            checkImage(data, preview->size, true);
            if (proofs) {
                sheet.begin(*proofs, 1, 1., {});
                const double x = (i % 8) * 160, y = (i / 8) * 182;
                sheet.picture(preview->page.get(), {x + 4, y + 4, 152, 152});
                sheet.words(label, {x, y + 157, 160, 22}, sheet.fitted(label, {14, 650}, 148, .7),
                            with(white), Side::Middle);
                require(sheet.end(), "pose contact sheet");
            }
        }
        record(dog ? L"Poses-Dog" : L"Poses", proofs);
    };
    poseSheet({});
    require(clips.size() == 47 && tricks.size() == 8, "all pose groups and tricks");
    require(!photo::badge(studio, *pet, 0) && !photo::badge(studio, *pet, 9),
            "unsupported trick badges");
    for (int trick : tricks) {
        const auto badge = photo::badge(studio, *pet, trick);
        const auto data = pixels(badge);
        const auto [w, h] = badge->size;
        require(std::max(w, h) == 112 && std::min(w, h) > 16, "trick badge dimensions");
        int solid = 0, clear = 0;
        for (size_t i = 3; i < data.size(); i += 4) {
            solid += data[i] == 255;
            clear += data[i] == 0;
        }
        require(solid > w * h / 10 && clear > w * h / 10, "transparent trick badge with visible pet");
    }
    // Optional cross-platform run. Use the starter dog and Acorn's offline
    // movement guide. Do not install a body or persist the imported design.
    if (!acorn.empty()) {
        const auto *dogFile = CatFile::named(L"Biscuit");
        const auto dog = dogFile ? dogFile->open() : nullptr;
        require(dog && dog->family == SCSpeciesDog && dog->name == L"Biscuit", "starter dog");
        Finish outfit;
        outfit.hat = Hat::wizard;
        outfit.clothes = Clothes::stars;
        const auto wizard = dressed(dog, outfit);
        require(wizard && wizard->finish == outfit, "dressed dog");
        poseSheet(wizard);
        const auto imported = exchange::read(acorn, SCSpeciesRedPanda);
        require(imported.mesh && imported.pet && imported.pet->imported &&
                    imported.pet->movement() == SCSpeciesRedPanda,
                "Acorn GLB and offline guide");
        const auto frame = [&](const CatRef &model, const photo::Shot &sample, const photo::Image &board,
                               int x, int y) {
            const auto image = lens.preview(studio, *model, sample);
            const auto data = pixels(image);
            checkImage(data, image->size, true);
            if (board) {
                sheet.begin(*board, 1, 1., {});
                sheet.picture(image->page.get(), {x * 256., y * 256., 256, 256});
                require(sheet.end(), "draw rotation sheet");
            }
        };
        photo::Shot sample;
        sample.scene = photo::Sticker;
        const auto triptych = canvas({768, 256}, {0, 0, 0, 0});
        constexpr int views[]{-45, 0, 120};
        for (int i = 0; i < 3; ++i) {
            sample.degrees = views[i];
            frame(imported.pet, sample, triptych, i, 0);
        }
        record(L"Import", triptych);
        // Match the eight trick and angle pairs in Art/Checks/PhotoChecks.swift.
        constexpr int angles[]{-135, -45, 0, 135, 45, 180, -90, 90};
        const CatRef subjects[]{base, wizard, imported.pet};
        for (int n = 0; n < 3; ++n) {
            const auto board = canvas({1024, 512}, {.65f, .65f, .65f});
            for (int i = 0; i < 8; ++i) {
                sample.choose(8 + i);
                require(sample.choice().trick == i + 1, "trick order");
                sample.degrees = angles[i];
                frame(subjects[n], sample, board, i % 4, i / 4);
            }
            record(L"Angles-" + std::to_wstring(n), board);
        }
        sample.choose(0);
        sample.degrees = views[2];
        const auto png = lens.png(studio, *imported.pet, sample);
        int w = 0, h = 0;
        const auto decoded = win::decode({png.data(), png.size()}, w, h);
        require(w == 1536 && h == 1536, "imported sticker print size");
        checkImage(decoded, {w, h}, true);
        const auto bitmap = photo::clipboardBitmap(png);
        require(bitmap.size() == sizeof(BITMAPV5HEADER) + decoded.size() &&
                    !std::memcmp(bitmap.data() + sizeof(BITMAPV5HEADER), decoded.data(), decoded.size()),
                "imported sticker bitmap preserves transparency");
        save(L"Import-Sticker", png);
        ++exports;
        std::puts("PASS 55 dog poses, 8 orientations each on Shadow, Biscuit and Acorn, "
                  "3 imported GLB views, full sticker PNG and DIBV5");
    }
    shot.choose(-1);
    require(shot.pose == int(all.size()) - 1, "previous wraps");
    shot.choose(int(all.size()));
    require(shot.choice().clip == SCSit, "next wraps");
    auto custom = std::make_shared<Cat>(*pet);
    custom->serial = Cat::another();
    auto wave = PoseBook::examples().at(1);
    wave.clip = SCSit;
    custom->animations = checkedActions({wave});
    custom->authored = animate(pet->motion(), custom->animations);
    shot.phase = .51;
    shot.degrees = 0;
    const auto plain = pixels(lens.preview(studio, *pet, shot));
    const auto moving = pixels(lens.preview(studio, *custom, shot));
    require(plain != moving, "camera ignored a custom motion");
    shot.scene = photo::Meadow;
    const auto full = pixels(lens.preview(studio, *custom, shot));
    shot.portrait = true;
    const auto closeup = lens.preview(studio, *custom, shot);
    require(full != pixels(closeup), "portrait framing");
    record(L"Portrait", closeup);
    shot.portrait = false;
    shot.caption.clear();
    require(full != pixels(lens.preview(studio, *custom, shot)), "caption and border reflow");

    require(sc_new_year_number(2026, 12) == 2027 && sc_new_year_number(2027, 1) == 2027 &&
                sc_new_year_number(2027, 11) == 2027 && sc_new_year_number(2027, 12) == 2028,
            "local calendar rollover");
    photo::Shot festive;
    festive.year = 2027;
    festive.degrees = -14;
    festive.scene = photo::NewYear;
    festive.caption = L"Shadow";
    const auto confetti = dressed(base, newYearLooks[0].outfit());
    const auto first = lens.preview(studio, *confetti, festive);
    const auto still = pixels(first);
    checkImage(still, first->size, false);
    const auto card = lens.png(studio, *confetti, festive);
    require(!card.empty(), "New Year render");
    save(L"Confetti-2027", card);
    // A solid radial stop turns the horizon and snow into flat, blown-out
    // discs. Sample clear patches beyond the subject in the exported image.
    int width = 0, height = 0;
    const auto lights = win::decode({card.data(), card.size()}, width, height);
    require(width == 2048 && height == 1536 && lights.size() == 4 * size_t(width) * height,
            "New Year export dimensions");
    const auto red = [&](int x, int y) { return lights[4 * (y * width + x) + 2]; };
    require(red(988, 460) > 60 && red(988, 460) < 134 &&
                red(620, 1244) > 120 && red(620, 1244) < 210,
            "firelight fades smoothly into the evening and snow");
    festive.fireworks = 1.5;
    require(still != pixels(lens.preview(studio, *confetti, festive)), "sky changes with time");
    festive.fireworks = double(SCNewYearSeconds);
    require(still == pixels(lens.preview(studio, *confetti, festive)), "hero at loop boundary");
    festive.fireworks = 0;
    festive.year = 2028;
    require(still != pixels(lens.preview(studio, *confetti, festive)), "year changes in artwork");
    festive.year = 2027;
    festive.portrait = true;
    const auto portrait = lens.preview(studio, *confetti, festive);
    auto framed = pixels(portrait);
    require(still != framed, "New Year portrait camera");
    require(!std::memcmp(still.data(), framed.data(), 4 * first->size.wide * 146),
            "greeting stays clear of the portrait");
    record(L"NewYear-Portrait", portrait);
    require(base->finish == original, "postcard does not affect the active pet");

    // All pointer events go to a private Ui. The four layouts each save a
    // different postcard and copy a sticker through the same user actions.
    struct Layout {
        int width, height;
        double dpi;
        bool panel, dark;
    };
    const Layout layouts[] = {{762, 444, 1, false, false},
                              {1152, 664, 1, false, true},
                              {380, 482, 1.5, true, false},
                              {344, 410, 1.25, true, true}};
    int scene = 0;
    for (const auto layout : layouts) {
        const auto [width, height, dpi, panel, dark] = layout;
        const Box area{0, 56, double(width), double(height)};
        const auto target =
            studio.canvas({int(std::ceil(width * dpi)), int(std::ceil(area.bottom() * dpi))});
        require(target && target->page, "editor target");
        const Look style{{1, .8235, .3412}, dark};
        Ui u(studio);
        u.reduced = true;
        PhotoBooth editor;
        CatRef actor = pet;
        double clock = 1;
        bool closed = false;
        auto frame = [&] {
            studio.clear(*target, style.page());
            clock += .05;
            u.begin(*target, dpi, clock, style);
            closed = editor.draw(u, studio, actor, L"Shadow", area, panel);
            require(u.end(), "editor draw failed");
            ++frames;
            std::set<Id> visible;
            for (const auto &c : u.controls) {
                require(visible.insert(c.key).second && !c.name.empty(), "duplicate or unnamed control");
                require(c.box.x >= area.x - .1 && c.box.right() <= area.right() + .1 &&
                            c.box.y >= area.y - .1 && c.box.bottom() <= area.bottom() + .1 &&
                            c.box.w > 0 && c.box.h > 0,
                        "control outside the photo page");
            }
        };
        const auto control = [&](Id key) -> Ui::Control {
            for (const auto &c : u.controls)
                if (c.key == key)
                    return c;
            throw std::runtime_error("photo control missing " + std::to_string(key));
        };
        const auto press = [&](Id key) {
            require(u.assist(key, true), "invoke control");
            frame();
            frame();
        };
        const auto keyboard = [&](UINT key, bool ctrl = false) {
            Event event{Event::Key};
            event.key = key;
            event.control = ctrl;
            u.feed(event);
            frame();
        };
        const auto click = [&](Id key) {
            const auto at = control(key).box.middle();
            for (auto kind : {Event::Down, Event::Up}) {
                u.feed({kind, at, SCPrimary});
                frame();
            }
            frame();
        };
        const auto tab = [&](int i) {
            if (panel)
                press(Ui::choiceKey(id("photo tabs"), i));
        };
        const auto choose = [&](int i) { press(Ui::choiceKey(id("photo scene"), i)); };
        const auto get = [&](bool copy, int index) {
            require(editor.pending && editor.pending->copy == copy, "wrong output request");
            auto result = std::move(*editor.pending);
            editor.pending.reset();
            const wstring title = photo::scenes[index];
            require(result.name == L"Shadow – " + title + L".png", "output filename");
            int w = 0, h = 0;
            const auto bgra = win::decode({result.png.data(), result.png.size()}, w, h);
            require(w == (copy ? 1536 : 2048) && h == 1536, "decoded print dimensions");
            checkImage(bgra, {w, h}, copy);
            if (copy || !scene) {
                // Exercise the exact fallback bytes without opening the system clipboard.
                const auto dib = photo::clipboardBitmap(result.png);
                BITMAPV5HEADER header{};
                require(dib.size() == sizeof header + bgra.size(), "bitmap byte count");
                std::memcpy(&header, dib.data(), sizeof header);
                require(header.bV5Size == sizeof header && header.bV5Width == w &&
                            header.bV5Height == -h && header.bV5Planes == 1 &&
                            header.bV5BitCount == 32 && header.bV5Compression == BI_BITFIELDS &&
                            header.bV5SizeImage == bgra.size(),
                        "top-down 32-bit clipboard bitmap");
                require(header.bV5RedMask == 0x00ff0000 && header.bV5GreenMask == 0x0000ff00 &&
                            header.bV5BlueMask == 0x000000ff && header.bV5AlphaMask == 0xff000000 &&
                            header.bV5CSType == 0x73524742,
                        "clipboard color and alpha masks");
                require(!std::memcmp(dib.data() + sizeof header, bgra.data(), bgra.size()),
                        "clipboard PBGRA must match the decoded PNG");
            }
            if (!copy || !scene)
                save(title, result.png);
            ++exports;
            editor.feedback(copy ? L"Copied" : L"Saved");
            frame();
        };
        frame();
        frame();
        require(control(Ui::choiceKey(id("photo scene"), 0)).checked, "initial scene");
        require(!editor.pending && !closed, "editor starts with no side effects");
        const auto image = control(id("photo preview")).box;
        u.feed({Event::Down, image.middle(), SCPrimary});
        frame();
        u.feed({Event::Up, image.middle() + Spot{image.w * .10, 0}, SCPrimary});
        frame();
        frame();
        require(control(id("photo preview")).name.find(L"12°") != wstring::npos, "drag turns the model");
        keyboard(VK_LEFT);
        require(control(id("photo preview")).name.find(L"7°") != wstring::npos, "keyboard angle");
        click(id("photo reset"));
        choose(scene);
        tab(1);
        click(id("photo pose"));
        require(control(Ui::choiceKey(id("photo groups"), 0)).checked, "favorite poses");
        keyboard(VK_ESCAPE);
        frame();
        require(!closed && control(id("photo pose")).enabled, "Escape closes only the chooser");
        press(id("photo pose"));
        press(Ui::choiceKey(id("photo groups"), 3));
        require(control(id("photo option", 34)).enabled, "last reaction visible");
        press(Ui::choiceKey(id("photo groups"), 1));
        const int trick = scene == 2 ? SCTrickHighFive : scene == 3 ? SCTrickStarJump : SCTrickHeartPaws;
        press(id("photo option", 7 + trick));
        require(control(id("photo pose")).name.find(wide(sc_trick_name(trick))) != wstring::npos,
                "trick chosen");
        const auto at = control(id("photo size")).name;
        require(u.assist(id("photo size"), false), "focus size");
        keyboard(VK_LEFT);
        require(control(id("photo size")).name != at, "adjust size");
        tab(2);
        click(id("photo clear"));
        Event letter{Event::Letter};
        letter.key = 'S';
        u.feed(letter);
        frame();
        frame();
        require(control(id("photo caption")).name == L"Caption, S", "caption editing");
        keyboard(VK_ESCAPE);
        require(!closed, "Escape leaves the field");
        click(id("photo reset"));
        choose(scene);
        tab(1);
        press(id("photo pose"));
        press(Ui::choiceKey(id("photo groups"), 1));
        press(id("photo option", 7 + trick));
        tab(0);
        const auto prefix = wstring(panel ? L"Panel" : L"Window") + (dark ? L"Dark" : L"Light");
        record(prefix, target, int(56 * dpi));
        if (dark)
            keyboard('S', true);
        else
            click(id("photo save"));
        get(false, scene);
        choose(photo::Sticker);
        require(control(Ui::choiceKey(id("photo scene"), 4)).checked, "sticker selection");
        for (const auto &c : u.controls)
            require(c.key != id("photo caption"), "sticker caption hidden");
        if (scene == 1)
            record(L"StickerEditor", target, int(56 * dpi));
        if (dark)
            keyboard('C', true);
        else
            click(id("photo copy"));
        get(true, photo::Sticker);
        choose(photo::NewYear);
        const auto fireworks = id("photo fireworks");
        const auto label = [&] { return control(fireworks).name; };
        require(label() == L"Next sky", "motion preference offers a frame at a time");
        record(L"NewYear-" + prefix, target, int(56 * dpi));
        const auto capture = [&] {
            click(id("photo save"));
            require(editor.pending && !editor.pending->copy && !editor.pending->png.empty(),
                    "full-size festive print");
            auto data = std::move(editor.pending->png);
            editor.pending.reset();
            ++exports;
            return data;
        };
        const auto hero = capture();
        click(fireworks);
        const auto other = capture();
        require(hero != other && other == capture(), "Next sky holds a distinct frame");
        for (int j = 0; j < 3; ++j)
            click(fireworks);
        require(hero == capture(), "four stills cycle");
        u.reduced = false;
        frame();
        require(label() == L"Play fireworks", "fireworks are opt-in");
        record(L"NewYear-Play-" + prefix, target, int(56 * dpi));
        click(fireworks);
        for (int i = 0; i < 9; ++i)
            frame();
        require(label() == L"Pause fireworks", "play fireworks");
        record(L"NewYear-Playing-" + prefix, target, int(56 * dpi));
        click(fireworks);
        require(label() == L"Resume fireworks", "pause fireworks");
        record(L"NewYear-Paused-" + prefix, target, int(56 * dpi));
        const auto paused = capture();
        clock += 10;
        frame();
        require(paused != hero && paused == capture(), "exact paused export despite elapsed time");
        click(fireworks);
        clock += double(SCNewYearSeconds);
        frame();
        require(label() == L"Play fireworks" && hero == capture(), "replay restores hero print");
        click(fireworks);
        frame();
        click(id("photo copy"));
        require(editor.pending && editor.pending->copy, "copy freezes sky");
        const auto copied = std::move(editor.pending->png);
        editor.pending.reset();
        frame();
        require(label() == L"Resume fireworks" && copied == capture(), "clipboard and file agree");
        u.reduced = true;
        choose(photo::Meadow);
        for (const auto &c : u.controls)
            require(c.key != fireworks, "fireworks controls hidden on other backdrops");
        tab(2);
        require(control(id("photo caption")).name == L"Caption, Shadow", "caption restored");
        actor = base;
        frame();
        frame();
        require(control(Ui::choiceKey(id("photo scene"), 0)).checked, "new subject resets camera");
        keyboard(VK_ESCAPE);
        require(closed && !editor.pending, "close without publishing");
        ++scene;
    }
    require(base->finish == original && pet->finish == clothes,
            "original and custom wardrobe unchanged");
    std::printf(
        "PASS Photo studio: %d checks, %zu poses (%zu tricks), 6 scenes, %d full PNGs, "
        "%d offscreen frames, 4 layouts, both themes, 8 badges, custom motion, portrait, die-cut alpha, "
        "save and copy requests, PNG and DIBV5 pixels\n",
        checks, all.size(), tricks.size(), exports, frames);
}
