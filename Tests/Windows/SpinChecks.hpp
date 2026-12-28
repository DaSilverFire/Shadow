#pragma once
// Render a consecutive four-pet comparison offscreen at 30 fps. Capture
// unscissored pixels first to check the desktop layer's real bounds.
static void spinFrames(const wstring &folder) {
    constexpr int side = 272, wide = side * 2, frames = 120;
    constexpr double dt = 1. / 30;
    check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "spin COM");
    {
        auto studio = Studio::open();
        check(bool(studio), "spin graphics");
        auto canvas = studio->canvas({side, side});
        check(bool(canvas), "spin target");
        struct Actor {
            CatRef pet;
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine{sc_create(76), sc_destroy};
            LoadWatch monitor;
            LoadingChase chase;
            int seen = 0;
        };
        Actor dogs[4];
        const wchar_t *bases[] = {L"Frankie", L"Pretzel", L"Schnitzel", L"Frankie"};
        for (int i = 0; i < 4; ++i) {
            auto &dog = dogs[i];
            dog.pet = CatFile::named(bases[i])->open();
            if (i == 3) {
                Finish f;
                f.selectLook(PetDesign::find(L"dapple"));
                dog.pet = dressed(dog.pet, f);
            }
            dog.monitor.chaseNext = i % 2 == 0;
            sc_use_model(dog.engine.get(), dog.pet->motion());
            sc_cursor_mode(dog.engine.get(), 2);
        }
        SCInput input{};
        input.pointer = {645, 378};
        input.screen = {0, 0, 1450, 865};
        input.scale = 1.;
        auto options = sc_defaults();
        options.size = 130;
        vector<uint8_t> pixels(side * side * 4), sheet(wide * wide * 4);
        int rendered = 0;
        for (int frame = -30; frame < frames; ++frame) {
            input.now += dt;
            for (int j = 0; j < 4; ++j) {
                auto &dog = dogs[j];
                const auto request = dog.monitor.step(input.now, frame >= 9 && frame < 87, true, false, false);
                const int wait = dog.pet->waitStyle(request, false);
                sc_loading(dog.engine.get(), wait);
                const auto output = sc_step(dog.engine.get(), options, input);
                dog.chase.followWait(dt, wait, output.clip, 1., true, false, false);
                if (frame < 0)
                    continue;
                SCPortrait p{};
                sc_portrait(dog.engine.get(), &p);
                check(!dog.chase.active() && p.boneCount == 48, "no runners or extra models");
                if (frame >= 30 && frame < 87) {
                    check(p.elevation > .85 && !p.markCount && wait == SCWaitLongDog, "spinning without a wheel");
                    ++dog.seen;
                }
                check(input.pointer.x == output.hotspot.x && input.pointer.y == output.hotspot.y, "physical click unchanged");
                const double tile = 4.76 * p.span, x0 = side * .5, y0 = side * .65;
                studio->clear(*canvas);
                check(studio->draw(*dog.pet, p, *canvas, x0, y0) &&
                      studio->read(*canvas, canvas->size, pixels.data(), side * 4), "desktop pose readback");
                int covered = 0, cropped = 0;
                for (int y = 0; y < side; ++y)
                    for (int x = 0; x < side; ++x) {
                        const auto *src = &pixels[(y * side + x) * 4];
                        if (src[3] > 80) {
                            ++covered;
                            cropped += std::abs(x + .5 - x0) > .64 * tile + 1 || y + .5 < y0 - .88 * tile - 1 ||
                                       y + .5 > y0 + .42 * tile + 1 || !x || !y || x == side - 1 || y == side - 1;
                        }
                        auto *dst = &sheet[((y + j / 2 * side) * wide + x + j % 2 * side) * 4];
                        constexpr int backgrounds[][3] = {{225, 235, 255}, {175, 215, 255}, {215, 233, 221}, {255, 218, 186}};
                        for (int c = 0; c < 3; ++c)
                            dst[c] = uint8_t(std::min(255, src[c] + (255 - src[3]) * backgrounds[j][c] / 255));
                        dst[3] = 255;
                    }
                if (cropped)
                    std::fprintf(stderr, "%d pixels outside on dog %d at frame %d\n", cropped, j, frame);
                check(covered > 900 && !cropped, "dog stays inside the desktop layer");
                ++rendered;
            }
            if (frame >= 0) {
                wchar_t name[36];
                std::swprintf(name, std::size(name), L"\\turn-%03d.png", frame);
                check(encode(folder + name, sheet.data(), wide, wide), "write spin frame");
            }
        }
        for (const auto &dog : dogs)
            check(dog.seen == 57, "all four bodies reach the turn");
        std::printf("PASS %d Windows dog poses in %d consecutive frames. No extra runners or lost pixels.\n", rendered, frames);
    }
    CoUninitialize();
}
