// Exercise real costume buffers and the timed splash in a private D3D texture.
// No window, operating-system input, stored profile or audio output is used.
#include "Encode.hpp"
#include "PetFraming.hpp"
#include "RenderComparison.hpp"
#include <stdexcept>

using namespace win;
namespace {
constexpr int side = 224, across = 5;
using Pixels = vector<uint8_t>;
std::string label;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(label + " " + message);
}

struct Sheet {
    int rows;
    Pixels pixels;
    explicit Sheet(int count) : rows(count), pixels(size_t(side * side * across * rows * 4)) {}
    void put(const Pixels &frame, int x, int y) {
        for (int j = 0; j < side; ++j)
            for (int i = 0; i < side; ++i) {
                const auto *from = &frame[(j * side + i) * 4];
                auto *to = &pixels[((y * side + j) * across * side + x * side + i) * 4];
                const int base[] = {223, 234, 241};
                for (int c = 0; c < 3; ++c)
                    to[c] = uint8_t(std::min(255, from[c] + (255 - from[3]) * base[c] / 255));
                to[3] = 255;
            }
    }
    void save(const wchar_t *path) const {
        if (path)
            check(encode(path, pixels.data(), across * side, rows * side), "write app-only sheet");
    }
};

int difference(const Pixels &a, const Pixels &b) {
    int count = 0;
    for (size_t i = 0; i < a.size(); i += 4)
        count += std::max({std::abs(int(a[i]) - b[i]), std::abs(int(a[i + 1]) - b[i + 1]),
                           std::abs(int(a[i + 2]) - b[i + 2]), std::abs(int(a[i + 3]) - b[i + 3])}) > 24;
    return count;
}
struct Renderer {
    std::unique_ptr<Studio> studio;
    std::shared_ptr<Studio::Canvas> canvas;
    explicit Renderer(bool warp) : studio(Studio::open(warp)) {
        check(bool(studio), "open studio");
        canvas = studio->canvas({side, side});
        check(bool(canvas), "create canvas");
    }
    Pixels draw(const Cat &pet, const SCPortrait &p, bool body = true, const RECT *clip = nullptr) {
        studio->clear(*canvas);
        const auto before = p;
        check(studio->draw(pet, p, *canvas, side / 2., side * .67, true, body, clip), "draw");
        check(p.boneCount == 48 && !std::memcmp(p.skin, before.skin, sizeof(p.skin)), "altered shared rig");
        Pixels pixels(side * side * 4);
        check(studio->read(*canvas, canvas->size, pixels.data(), side * 4), "readback");
        return pixels;
    }
};

#include "SetDraws.hpp"

void bounds(const Pixels &frame, double tile) {
    int count = 0;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            if (frame[4 * (y * side + x) + 3] < 100)
                continue;
            ++count;
            // Actual bounds used for a normal desktop frame in Stage::show.
            if (std::abs(x + .5 - side / 2.) > .64 * tile + 1 ||
                y + .5 < side * .67 - .88 * tile - 1 || y + .5 > side * .67 + .42 * tile + 1) {
                std::fprintf(stderr, "%s at %d,%d, tile %.2f\n", label.c_str(), x, y, tile);
                check(false, "desktop clipping");
            }
        }
    check(count > 300, "empty frame");
}

// Draw past the turntable's actual scissor. Inspecting only the visible
// square would miss the missing tail tip and muzzle on the far side.
void editor(Renderer &renderer) {
    constexpr int pad = 48, extent = side + pad * 2;
    auto canvas = renderer.studio->canvas({extent, extent});
    check(bool(canvas), "turntable surface");
    Pixels pixels(extent * extent * 4);
    int frames = 0;
    const auto inspect = [&](const Cat &pet, const Framing &camera, const SCPortrait &p) {
        renderer.studio->clear(*canvas);
        check(renderer.studio->draw(pet, p, *canvas, pad + side * camera.middle.x, pad + side * camera.middle.y, !pet.paleLine) &&
              renderer.studio->read(*canvas, canvas->size, pixels.data(), extent * 4), "turntable readback");
        int solid = 0;
        for (int y = 0; y < extent; ++y)
            for (int x = 0; x < extent; ++x)
                if (pixels[(y * extent + x) * 4 + 3] > 80) {
                    ++solid;
                    check(x >= pad + 3 && y >= pad + 3 && x < pad + side - 3 && y < pad + side - 3, "turntable crop");
                }
        check(solid > 1100, "empty turntable");
        ++frames;
    };
    for (const auto *name : {L"Noodle", L"Pearl", L"Churro"}) {
        label = narrow(name) + " Pretzel Twist";
        Finish f;
        f.wearMeme(costume(SCFlourishTwist));
        const auto pet = dressed(CatFile::named(name)->open(), f);
        Framing camera;
        for (double yaw : {pi / 4, -3 * pi / 4}) {
            camera.look(*pet, SCIdle, yaw);
            const auto idle = camera;
            camera.look(*pet, SCIdle, yaw, SCFlourishTwist);
            for (int frame : {1, 8, 9, 22, 23, 35}) {
                SCPortrait p{};
                sc_model_flourish(pet->motion(), SCFlourishTwist, frame / 36., -1, .085, yaw, side * camera.scale, &p);
                inspect(*pet, camera, p);
            }
            camera.look(*pet, SCIdle, yaw);
            check(camera.scale == idle.scale && camera.middle.x == idle.middle.x && camera.middle.y == idle.middle.y, "restore idle camera");
        }
    }
    label = "Flynn Lead Singer";
    Finish f;
    f.wearMeme(costume(SCFlourishSolo));
    const auto pet = dressed(CatFile::named(L"Flynn")->open(), f);
    Framing camera;
    for (double yaw : {-1.57, -1.20, 1.20, 1.57})
        for (double phase : {19. / 60, .4, .52}) {
            const int clip = phase < .4 ? SCIdle : SCRun;
            camera.look(*pet, clip, yaw);
            SCPortrait p{};
            sc_model_portrait(pet->motion(), clip, phase, yaw, side * camera.scale, &p);
            inspect(*pet, camera, p);
        }
    label = "Flynn No Take, Only Throw";
    f.wearMeme(costume(SCFlourishFetch));
    const auto fetch = dressed(pet, f);
    for (double yaw : {-pi / 2, pi / 2}) {
        camera.look(*fetch, SCIdle, yaw, SCFlourishFetch);
        for (int frame : {4, 5, 6, 7}) {
            SCPortrait p{};
            sc_model_flourish(fetch->motion(), SCFlourishFetch, frame / 24., -1, .085, yaw, side * camera.scale, &p);
            inspect(*fetch, camera, p);
        }
    }
    std::printf("PASS %d editor poses with a clear 3px border around tails, microphones and balls\n", frames);

    // Keep these samples in sync with LookChecks.replayMargins on macOS.
    struct Prop {
        const wchar_t *name;
        int kind;
        double angle, progress;
    };
    constexpr Prop props[] = {
        {L"Birch", SCFlourishDive, pi / 2, .684},   {L"Ember", SCFlourishSong, pi / 2, .834},
        {L"Noodle", SCFlourishTwist, pi / 4, 8. / 36}, {L"Noodle", SCFlourishTwist, 3 * pi / 4, 8. / 36},
        {L"Kodiak", SCFlourishSnoop, pi / 2, .61},  {L"Flynn", SCFlourishFetch, pi / 2, .22},
        {L"Onyx", SCFlourishSolo, 1.2, .42},        {L"Ash", SCFlourishCookie, pi / 2, .833},
        {L"Cedar", SCFlourishBamboo, pi / 2, .89},   {L"Shadow", SCFlourishCheer, .1, .52},
    };
    const int before = frames;
    for (const auto &prop : props) {
        const auto *file = CatFile::named(prop.name);
        label = narrow(prop.name);
        check(file && file->name == prop.name, "missing replay model");
        const auto base = file->open();
        check(bool(base), "open replay model");
        Finish outfit;
        outfit.wearMeme(costume(prop.kind));
        const auto actor = dressed(base, outfit);
        for (double yaw : {-prop.angle, prop.angle}) {
            Framing shot;
            shot.look(*actor, SCIdle, yaw, prop.kind);
            const Spot origin = shot.middle;
            SCPortrait replay{}, rest{};
            sc_model_flourish(actor->motion(), prop.kind, prop.progress, -1, .34, yaw, shot.scale * side, &replay);
            inspect(*actor, shot, replay);
            shot.look(*actor, SCIdle, yaw, prop.kind);
            sc_model_portrait(actor->motion(), SCIdle, .57, yaw, shot.scale * side, &rest);
            check(replay.reaction == prop.kind && !rest.reaction && replay.span > 0 && replay.span == rest.span &&
                      origin.x == shot.middle.x && origin.y == shot.middle.y, "camera moved on return to idle");
        }
    }
    std::printf("PASS %d cross-platform replay poses with complete props and a fixed camera\n", frames - before);
}

void outfits(Renderer &renderer, const wchar_t *path) {
    Sheet gallery(int(std::size(costumes)));
    int tested = 0, crossings = 0;
    for (const auto &file : CatFile::all()) {
        const auto base = file.open();
        check(bool(base), "missing model");
        vector<Finish> designs(1);
        for (const auto &look : PetDesign::all()) {
            if (look.base == file.name) {
                Finish f;
                f.selectLook(&look);
                designs.push_back(f);
            }
        }
        for (const auto &finish : designs) {
            auto normal = dressed(base, finish);
            for (const auto &style : costumes) {
                if (style.family != base->family)
                    continue;
                label = narrow(file.name + L"/" + finish.lookKey + L"/" + style.key);
                Finish recipe = finish;
                recipe.wearMeme(&style);
                const auto pet = dressed(base, recipe);
                const bool sample = finish.lookKey.empty() && file.name == speciesInfo(base->family).favorite;
                for (int k = 0; k < (sample ? across : 3); ++k) {
                    const double heading[] = {style.heading, -1.45, 1.45, .22, 3.05};
                    const double phase[] = {style.moment, .38, .61, .8, .45};
                    SCPortrait p{};
                    sc_model_flourish(pet->model, style.kind, phase[k], -1, .06, heading[k], 108, &p);
                    check(p.reaction == style.kind && std::abs(p.reactionPhase - phase[k]) < .0001, "costume clock");
                    const auto image = renderer.draw(*pet, p);
                    bounds(image, p.span * 4.76);
                    if (sample)
                        gallery.put(image, k, int(&style - costumes));
                    if (!k) {
                        check(difference(image, renderer.draw(*normal, p)) > 48, "costume missing");
                        Finish own = recipe;
                        own.ownMemeCoat = true;
                        own.coat = 0x2055c9;
                        own.marks = Finish::Blaze;
                        check(difference(image, renderer.draw(*dressed(base, own), p)) > 120, "custom coat missing");
                    }
                    if (k == 2) {
                        // Hold a pose on a screen boundary. Only the intended
                        // half of the offscreen target may receive pixels.
                        const RECT region{side / 2, 0, side, side};
                        const auto clipped = renderer.draw(*pet, p, true, &region);
                        int inside = 0;
                        for (int j = 0; j < side * side; ++j) {
                            if (j % side < side / 2)
                                check(clipped[4 * j + 3] == 0, "pixels escaped the clip");
                            else
                                inside += clipped[4 * j + 3] > 96;
                        }
                        check(inside > 30, "clipping removed the visible side");
                        ++crossings;
                    }
                }
                ++tested;
            }
        }
    }
    // The 32 extra cat/dog coats also get every wearable for their family.
    constexpr int combinations = (13 + 19 + 32) * 8 + (10 + 10 + 5 + 5) * 5 + (5 + 5) * 3 + 6 * 3 * 2;
    check(tested == combinations && crossings == tested, "missing design");
    gallery.save(path);
    std::printf("PASS %d costume and coat combinations, %d edge clips\n", tested, crossings);
}

void splashes(Renderer &renderer, const wchar_t *path) {
    Sheet gallery(2);
    int row = 0;
    for (const auto *name : {L"Shadow", L"Koda"}) {
        const bool dog = row == 1;
        const auto base = CatFile::named(name)->open();
        Finish f;
        f.wearMeme(costume(dog ? L"geeble" : L"gnarp"));
        f.ownMemeCoat = true;
        f.coat = dog ? 0x224cdc : 0xe83928;
        const auto pet = dressed(base, f);
        label = narrow(name);
        std::unique_ptr<SCCompanion, decltype(&sc_destroy)> buddy(sc_create(1919), sc_destroy);
        sc_use_model(buddy.get(), pet->model);
        sc_cursor_mode(buddy.get(), 2);
        SCInput input{};
        input.pointer = {800, 500};
        input.scale = 1;
        input.screen = {0, 0, 1600, 1000};
        auto o = sc_defaults();
        o.size = 108;
        int captured = 0;
        for (int i = -60; i < 175; ++i) {
            if (!i)
                sc_pop(buddy.get());
            input.now += 1. / 120;
            const auto frame = sc_step(buddy.get(), o, input);
            check(frame.hotspot.x == 800 && frame.hotspot.y == 500, "impact displaced pointer");
            constexpr int instants[] = {38, 63, 79, 96, 112};
            if (captured >= across || i != instants[captured])
                continue;
            SCPortrait p{};
            sc_portrait(buddy.get(), &p);
            const auto result = renderer.draw(*pet, p);
            gallery.put(result, captured, row);
            if (captured >= 1 && captured <= 3) {
                check(p.impactAlpha > .5f, "missing impact clock");
                const auto ink = renderer.draw(*pet, p, false);
                int tinted = 0;
                for (int k = 0; k < side * side * 4; k += 4) {
                    const int d = int(ink[k]) - ink[k + 2];
                    tinted += ink[k + 3] > 150 && (dog ? d > 80 : d < -80);
                }
                check(tinted > 35, "impact did not inherit the selected coat");
                p.markCount = 0;
                check(!difference(ink, renderer.draw(*pet, p, false)), "drew fallback marks on the splash");
            } else
                check(p.impactAlpha == 0, "impact outside its window");
            ++captured;
        }
        check(captured == across, "missing splash frames");
        ++row;
    }
    gallery.save(path);
    std::puts("PASS 10 splash and return frames, both tints and fallback suppression");
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    try {
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM");
        const bool warp = argc == 2 && !std::wcscmp(argv[1], L"--warp");
        {
            Renderer renderer(warp);
            if (argc > 1 && !std::wcscmp(argv[1], L"--pieces")) {
                setDraws(renderer, argc > 2 ? argv[2] : nullptr);
            } else {
                editor(renderer);
                splashes(renderer, argc > 2 ? argv[2] : nullptr);
                outfits(renderer, argc > 1 && !warp ? argv[1] : nullptr);
            }
        }
        CoUninitialize();
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
