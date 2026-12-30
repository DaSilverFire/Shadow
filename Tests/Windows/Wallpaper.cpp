// The actual Free Roam planner, Settings button, D3D compositor and hidden
// Stage on invented work areas. No live screens, windows, input or profiles.
#include "Pages.hpp"
#include "Stage.hpp"
#include "PetFiles.hpp"
#include "PaperRoute.hpp"
#include "PaperArch.hpp"
#include "WanderArt.hpp"
#include <fstream>
#include <iomanip>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
using namespace win;

namespace {
namespace fs = std::filesystem;
using Pixels = vector<uint8_t>;
int checks = 0, renders = 0;
void check(bool value, const char *label) {
    ++checks;
    if (!value)
        throw std::runtime_error(label);
}
Pixels read(Studio &studio, Studio::Canvas &canvas) {
    const auto size = canvas.size;
    Pixels data(size_t(size.wide) * size.high * 4);
    check(studio.read(canvas, size, data.data(), size.wide * 4), "private readback");
    ++renders;
    return data;
}
void save(const fs::path &file, const Pixels &data, Size size) {
    const auto png = encode(data.data(), size.wide, size.high);
    check(!png.empty(), "PNG encode");
    exchange::saveBytes(file.wstring(), png.data(), png.size(), false);
}
int ink(const Pixels &data) {
    int n = 0;
    for (size_t j = 3; j < data.size(); j += 4)
        if (data[j] > 2)
            ++n;
    return n;
}
int maxStep(const Pixels &a, const Pixels &b) {
    int peak = 0;
    check(a.size() == b.size(), "matching surfaces");
    for (size_t i = 0; i < a.size(); ++i)
        peak = std::max(peak, std::abs(int(a[i]) - b[i]));
    return peak;
}
struct Engine {
    SCCompanion *model = sc_create(7465);
    explicit Engine(const Cat &cat) {
        check(model != nullptr, "pose engine");
        sc_use_model(model, cat.motion());
    }
    ~Engine() { sc_destroy(model); }
};
CatRef pet(const wchar_t *name) {
    auto file = CatFile::named(name);
    const auto p = file ? file->open() : CatRef{};
    check(p && p->motion(), "pet model");
    return p;
}

struct Patch {
    static constexpr Size size{360, 320};
    Studio &studio;
    Ui ui;
    std::shared_ptr<Studio::Canvas> canvas;
    const Spot origin{180., 190.};
    const Box area{0, 0, 360, 320};
    explicit Patch(Studio &s) : studio(s), ui(s), canvas(s.canvas(size)) {
        check(canvas && canvas->page, "canvas");
    }
    Pixels draw(const Cat &cat, const Wander::Frame &f, const SCPortrait &pose = {}, double scale = 1,
                Colour background = {0, 0, 0, 0}) {
        studio.clear(*canvas, background);
        ui.begin(*canvas, scale, f.age, {});
        check(drawWander(ui, cat, pose, f, {origin.x / scale, origin.y / scale},
                         {0, 0, area.w / scale, area.h / scale}) &&
                  ui.end(),
              "render layered paper");
        check(studio.hasPaper(), "D3D wallpaper shader loaded");
        Ref<ID3D11ShaderResourceView> previous;
        studio.immediate()->PSGetShaderResources(0, 1, previous.put());
        check(!previous, "paper height map still bound after draw");
        return read(studio, *canvas);
    }
    void transfers(const Cat &cat) {
        Wander::Frame f;
        f.size = 110;
        f.sink = 1;
        f.move = Wander::Dive;
        f.fold = .97;
        f.direction = -1;
        f.age = 2.1;
        f.elapsed = 1.36;
        const auto start = studio.paperUpdates();
        const auto initial = studio.paperUsage();
        const auto edge = draw(cat, f);
        check(ink(edge) > 250 && studio.paperUpdates() == start, "fold alone needs no relief upload");
        f.ripple = .96;
        const auto both = draw(cat, f);
        check(studio.paperUpdates() == start + 1 && ink(both) > ink(edge) + 250,
              "back and front should use just one upload");
        f.ripple = 0;
        check(maxStep(draw(cat, f), edge) <= 2 && studio.paperUpdates() == start + 1,
              "previous paw in a fresh fold");
        f.move = Wander::Under;
        f.fold = 0;
        check(!ink(draw(cat, f)) && studio.paperUpdates() == start + 1, "disabled relief still visible");
        f.ripple = 1;
        const auto first = draw(cat, f);
        const auto rabbit = draw(*pet(L"Clover"), f);
        check(first != rabbit && ink(first) > 900 && ink(rabbit) > 900, "independent animal shapes");
        check(maxStep(draw(cat, f), first) <= 2 && studio.paperUpdates() == start + 4,
              "switching families must restore the original height field");
        f.ripple = 0;
        check(!ink(draw(cat, f)) && studio.paperUpdates() == start + 4, "lingering height map");
        const auto end = studio.paperUsage();
        check(end.prepared == initial.prepared + 3 && end.imprints == initial.imprints + 4 &&
                  end.profiles == initial.profiles, "new mesh only on body change");
        std::puts("PASS eight frames, four relief uploads, fresh folds, family switch and empty frames");
    }
    void reuse(const Cat &cat) {
        Wander::Frame f;
        f.move = Wander::Under;
        f.sink = f.ripple = 1;
        f.direction = -1;
        f.size = 126;
        f.pace = 180;
        f.age = .7;
        const auto original = draw(cat, f);
        const auto initial = studio.paperUsage();
        Cat dressed = cat;
        dressed.serial = Cat::another();
        check(maxStep(original, draw(dressed, f)) <= 2 && studio.paperUsage().prepared == initial.prepared,
              "same body and movement do not refit");
        std::weak_ptr<SCModel> retained, animated;
        {
            auto next = pet(L"Biscuit");
            Cat other = *next;
            retained = other.owner;
            SCMotionKey keys[2]{};
            keys[0].clip = keys[1].clip = SCIdle;
            keys[1].phase = 1;
            other.authored.reset(sc_motion_actor(other.model, keys, 2), sc_model_close);
            check(bool(other.authored), "authored movement fixture");
            animated = other.authored;
            check(draw(*next, f) != original, "different body");
            check(ink(draw(other, f)) > 800 && studio.paperUsage().prepared == initial.prepared + 2,
                  "same pet with a new motion guide must refit");
        }
        check(!retained.expired() && !animated.expired(), "borrowed models released before mesh");
        // A non-owning view may be drawn, but must never lend a raw
        // model pointer to a cache. This exercises the short-lived path.
        Cat unowned = cat;
        unowned.owner.reset();
        const auto fallback = draw(unowned, f);
        check(ink(fallback) > 800 && maxStep(original, fallback) > 20, "family fallback unavailable");
        check(animated.expired(), "old motion held across fallback");
        check(maxStep(original, draw(cat, f)) <= 2, "family fallback leaked into mesh");
        const auto end = studio.paperUsage();
        check(end.prepared == initial.prepared + 3 && end.imprints == initial.imprints + 4 &&
                  end.profiles == initial.profiles + 1, "unexpected cached surface or resolution");
        std::puts("PASS model retention, actor replacement, 192x160 fallback and 384x320 recovery");
    }
    // Exercise the real catalog and compositor. Two dogs using the same
    // movement guide can have different visible ears.
    void profiles(const fs::path &out) {
        const auto folder = out / L"Profiles";
        check(fs::create_directory(folder), "new relief directory");
        std::map<int, CatRef> samples;
        int opened = 0, peak = 0;
        const auto uploads = studio.paperUpdates();
        const auto usage = studio.paperUsage();
        for (const auto &file : CatFile::all()) {
            const auto cat = file.open();
            check(cat && cat->model && cat->name == file.name, "actual animal for relief");
            const auto family = cat->movement();
            const bool tall = family == SCSpeciesDog ? sc_paper_prick_ears(cat->model) != 0 : cat->longEars();
            const int key = 2 * int(family) + int(tall);
            if (!samples.count(key) || file.name == L"Biscuit" || file.name == L"Clover")
                samples[key] = cat;
            if (file.name == L"Biscuit")
                check(family == SCSpeciesDog && tall, "Biscuit needs upright ears");
            Wander::Frame f;
            f.move = Wander::Under;
            f.sink = f.ripple = 1;
            f.size = 92;
            f.age = .18;
            f.pace = 426;
            const auto picture = draw(*cat, f);
            check(ink(picture) > 800, "visible animal relief");
            ++opened;
        }
        check(opened == 109 && studio.paperUpdates() == uploads + opened, "one upload for each animal");
        check(studio.paperUsage().imprints == usage.imprints + opened && studio.paperUsage().profiles == usage.profiles,
              "built-in animal unexpectedly used a family silhouette");
        check(samples.size() == SCSpeciesCount + 3, "expected ear variants for fox, dog and rabbit");
        vector<Pixels> signatures;
        for (const auto &[key, cat] : samples) {
            Wander::Frame f;
            f.move = Wander::Under;
            f.sink = f.ripple = 1;
            f.size = 116;
            f.age = 1.3;
            f.pace = 270;
            f.direction = -.0001;
            const auto before = draw(*cat, f);
            f.direction = .0001;
            peak = std::max(peak, maxStep(before, draw(*cat, f)));
            f.size = 132;
            f.age = .18;
            f.pace = 426;
            f.direction = 1;
            const auto original = draw(*cat, f);
            for (const auto &known : signatures)
                check(maxStep(known, original) > 12, "two species or ear profiles look identical");
            signatures.push_back(original);
            const auto left = f.anchor.x;
            f.cover = std::make_shared<vector<SCDisplay>>(1, SCDisplay{left, -500, 500, 1000});
            const auto half = draw(*cat, f);
            int removed = 0, retained = 0;
            for (size_t i = 3; i < half.size(); i += 4) {
                if ((i / 4) % size.wide >= size.wide / 2) {
                    if (half[i]) throw std::runtime_error("relief visible over a window");
                    removed += original[i];
                } else {
                    if (std::abs(int(original[i]) - half[i]) > 2)
                        throw std::runtime_error("mask changed uncovered lighting");
                    retained += half[i];
                }
            }
            check(removed > 512 && retained > 512, "both sides of a window edge");
            f.cover.reset();
            for (int i = 0; i < 3; ++i) {
                f.direction = i - 1;
                f.beat = .8 * i;
                const auto file = std::to_wstring(100 + key) + L"-" + cat->name + L"-" + std::to_wstring(i) + L".png";
                save(folder / file, draw(*cat, f, {}, 1., {.69f, .66f, .76f, 1.f}), size);
            }
        }
        std::printf("Imprint: %d bodies, %zu distinct profiles, %zu half masks, peak pivot step %d\n",
                    opened, signatures.size(), samples.size(), peak);
        check(peak <= 2, "same-edge relief flip across animal profiles");
    }
    // Compare both passes to an unoccluded drawing. The final, 64th window
    // masks only part of the pet. Every pixel outside it must be unchanged.
    void covers(const Cat &cat, int side, bool front) {
        Wander::Frame f;
        f.size = 112;
        f.anchor = {-1738.75, 527.25};
        f.direction = side;
        f.sink = 1;
        f.move = front ? Wander::Dive : Wander::Under;
        f.fold = front ? .95 : 0;
        f.ripple = front ? 0 : 1;
        f.elapsed = .7;
        f.age = 1.2;
        f.beat = 2.45;
        const auto reference = draw(cat, f);
        check(ink(reference) > 600, "paper pass visible");
        auto mask = std::make_shared<vector<SCDisplay>>();
        for (int n = 0; n < 63; ++n)
            mask->push_back({f.anchor.x, f.anchor.y + 92, 1, 1});
        const int left = front ? (side < 0 ? 68 : 238) : 162;
        const int top = front ? 122 : 116;
        const int wide = front ? 54 : 36, high = 65;
        mask->push_back(
            {f.anchor.x + left - origin.x, f.anchor.y + top - origin.y, double(wide), double(high)});
        f.cover = mask;
        auto actual = draw(cat, f, {}, 1.25);
        int vanished = 0, preserved = 0;
        for (int y = 0; y < size.high; ++y)
            for (int x = 0; x < size.wide; ++x) {
                const size_t i = (size_t(y) * size.wide + x) * 4;
                const bool masked = x >= left && x < left + wide && y >= top && y < top + high;
                if (masked) {
                    if (reference[i + 3] > 2)
                        ++vanished;
                    check(!(actual[i] | actual[i + 1] | actual[i + 2] | actual[i + 3]),
                          "paper painted over a foreground window");
                } else {
                    if (actual[i + 3] > 2)
                        ++preserved;
                    for (int ch = 0; ch < 4; ++ch)
                        if (std::abs(int(actual[i + ch]) - reference[i + ch]) > 1)
                            throw std::runtime_error("ink outside the cover changed");
                }
                for (int ch = 0; ch < 3; ++ch)
                    if (actual[i + ch] > actual[i + 3] + 1)
                        throw std::runtime_error("paper not premultiplied");
            }
        check(vanished > 120 && preserved > 100, "cover removes only its intersecting portion");
        f.cover = std::make_shared<vector<SCDisplay>>(
            1, SCDisplay{f.anchor.x - 250, f.anchor.y - 250, 500, 500});
        check(!ink(draw(cat, f)), "a covered frame must be completely empty");
        std::printf("Mask %s side %+d, hidden %d, retained %d\n", front ? "fold" : "relief", side,
                    vanished, preserved);
    }
    // Until the nose dips under the overhang the reaching paw is in front.
    // The foreground roll must then sit above the opening, not fill it in.
    void arch(const Cat &cat, int side) {
        Wander::Frame f;
        f.move = Wander::Dive;
        f.direction = side;
        f.size = 122;
        f.elapsed = 1.26;
        f.fold = .92;
        const auto movement = sc_roam_paper(f);
        auto data = paperLayers(f, movement, origin, 1);
        data.edge[2] = 1;
        auto flap = [&](float depth) {
            data.travel[2] = depth;
            studio.clear(*canvas);
            check(studio.paper(*canvas, data, {0, 0, size.wide, size.high}, cat, f), "raised front edge");
            return read(studio, *canvas);
        };
        check(!ink(flap(0)), "the paw should start in front of the roll");
        const auto front = flap(.25f);
        const PaperArch arch{movement.pinch, movement.curl, .25};
        int touched = 0, outside = 0;
        for (int x = 0; x < size.wide; ++x) {
            const double d = .94 - side * (x + .5 - origin.x) / f.size;
            const auto rim = arch.at(d);
            for (int y = 0; y < size.high; ++y) {
                if (front[4 * (y * size.wide + x) + 3] < 5) continue;
                const double v = .38 - (y + .5 - origin.y) / f.size;
                outside += v < rim.height - .01 || v > rim.height + rim.thickness + .01 ||
                           d < 0 || arch.shelter(d) <= 0;
                ++touched;
            }
        }
        std::printf("Arch %+d: %d pixels on rim, %d outside\n", side, touched, outside);
        check(touched > 200 && !outside, "lip crossed the dark opening");
    }

    // Measure the actual trailing edge. The shadow can reach beyond the
    // visible roll and the front pass follows only the covered portion.
    void cornerEnd(const Cat &cat, int side) {
        constexpr Size extent{720, 602};
        const Spot root{180, 185};
        const RECT clip{0, 0, extent.wide, extent.high};
        auto plane = studio.canvas(extent);
        check(plane && plane->page, "2x corner target");
        for (bool tall : {false, true}) {
            Wander::Frame f;
            f.move = Wander::Dive;
            f.direction = side;
            f.anchor = f.ground = {-810.25, 231.875};
            f.size = 216.;
            f.elapsed = 2.55 * (tall ? .60 : .85);
            f.sink = tall ? .46 : 1.;
            f.fold = tall ? .99 : .25;
            const auto motion = sc_roam_paper(f);
            const PaperArch arch{motion.pinch, f.fold, f.sink};
            for (bool front : {false, true}) {
                auto paint = [&]() {
                    auto data = paperLayers(f, motion, root, 2.);
                    data.edge[2] = front ? 1.f : 0.f;
                    studio.clear(*plane);
                    check(studio.paper(*plane, data, clip, cat, f), "paper edge at 2x");
                    return read(studio, *plane);
                };
                const auto distance = [&](int x) { return side * (2 * root.x - x - .5) / f.size; };
                f.cover.reset();
                const auto whole = paint();
                double end = -2.;
                for (int y = 0; y < extent.high; ++y)
                    for (int x = 0; x < extent.wide; ++x)
                        if (whole[4 * (y * extent.wide + x) + 3])
                            end = std::max(end, distance(x));
                const double limit = front ? std::min(arch.span(), arch.depth() + .08) - .94 : arch.span() - .94;
                check(end > limit - .19 && end <= limit + .006 && end < 1.61,
                      "shadow or front roll ended at an unexpected position");
                const double start = end - .11;
                const double cut = f.anchor.x - side * start * f.size;
                f.cover = std::make_shared<vector<SCDisplay>>(
                    1, SCDisplay{side < 0 ? cut : cut - 640., f.anchor.y - 512., 640., 1024.});
                const auto covered = paint();
                int hidden = 0, kept = 0, leaked = 0;
                for (int y = 0; y < extent.high; ++y)
                    for (int x = 0; x < extent.wide; ++x) {
                        const auto i = 4 * (y * extent.wide + x);
                        if (distance(x) > start + .005) {
                            hidden += whole[i + 3] > 0;
                            leaked += covered[i + 3] != 0;
                        } else if (distance(x) < start - .005 && whole[i + 3]) {
                            check(!std::memcmp(&whole[i], &covered[i], 4), "window changed uncovered roll");
                            ++kept;
                        }
                    }
                std::printf("Corner end %+d %s %.2f: extent %.5f, %d masked, %d kept, %d leaks\n",
                            side, front ? "front" : "back", f.fold, end, hidden, kept, leaked);
                check(hidden > 25 && kept > 500 && !leaked, "trailing paper mask");
            }
        }
    }

    // Reassemble each layer separately. During entry the body should
    // extend into the shade below the lip. The far corner opens sideways.
    void position(const Cat &cat, int side, bool entering, double k) {
        Wander::Frame f;
        f.size = 72 * k;
        f.anchor = f.ground = {-823.75, 275.125};
        f.move = entering ? Wander::Dive : Wander::Emerge;
        f.clip = entering ? SCDuck : SCPeek;
        f.phase = .4;
        f.direction = side;
        f.yaw = side * (entering ? 1.51 : -1.05);
        f.elapsed = entering ? .49 * 2.55 : .42 * 2.15;
        f.age = 4.35;
        f.sink = entering ? .23 : .332;
        f.fold = .80;
        f.ripple = .22;
        Engine engine(cat);
        SCPortrait p{};
        const auto original = f.anchor;
        poseWander(engine.model, f, sc_defaults(), f.age, p);
        const auto move = sc_roam_paper(f);
        check(move.pinch > .4 && move.dx * side > .05 && move.curl > .5, "open corner");
        const auto actual = draw(cat, f, p, k);
        const RECT clip{0, 0, size.wide, size.high};
        const double px = origin.x + move.dx * f.size;
        const double py = origin.y + move.dy * f.size;
        const auto params = paperLayers(f, move, {origin.x / k, origin.y / k}, k);
        auto sheet = [&](float front) {
            auto data = params;
            data.edge[2] = front;
            auto stance = f;
            stance.direction = move.heading;
            studio.clear(*canvas);
            check(studio.paper(*canvas, data, clip, cat, stance), "separate paper pass");
            return read(studio, *canvas);
        };
        const auto back = sheet(0);
        const auto flap = sheet(1);
        studio.clear(*canvas);
        check(studio.paperPet(cat, p, *canvas, px, py, clip, params), "visible actor");
        const auto actor = read(studio, *canvas);
        Ref<ID3D11Buffer> lingering;
        studio.immediate()->PSGetConstantBuffers(5, 1, lingering.put());
        check(!lingering, "lingering cut after the corner");
        studio.clear(*canvas);
        check(studio.draw(cat, p, *canvas, px, py, true, true, &clip), "ordinary pose");
        const auto whole = read(studio, *canvas);
        const auto ramp = [](double a, double b, double x) {
            const auto t = std::clamp((x - a) / (b - a), 0., 1.);
            return t * t * (3 - 2 * t);
        };
        const auto lift = move.curl * (entering ? 1. : 1. + .39 * ramp(.08, .36, f.sink));
        const PaperArch arch{move.pinch, move.curl, f.sink};
        int held = 0, hidden = 0, through = 0, peak = 0, error = 0, tone = 0;
        for (int y = 0; y < size.high; ++y)
            for (int x = 0; x < size.wide; ++x) {
                const size_t i = (size_t(y) * size.wide + x) * 4;
                const double d = .94 - side * (x + .5 - origin.x) / f.size;
                const double v = .38 - (y + .5 - origin.y) / f.size;
                const auto t = std::clamp(d / std::max(.001, 1.24 * move.pinch), 0., 1.);
                const auto lip = entering ? arch.at(d).height : lift * (1 - t) * (1.17 - .24 * t);
                const auto aa = std::max(.004, (entering ? .88 : .82) / f.size);
                const auto lipEnd = move.pinch * (1.24 - .24 * std::clamp(v / std::max(.001, lift), 0., 1.));
                const double along = std::clamp(d / std::max(.001, move.pinch), 0., 1.);
                const double above = v - lift * (1.17 - .17 * along * along);
                const auto distance = entering ? lip - v : std::max(d - lipEnd, above - 1.8);
                const auto depth = entering ? arch.shelter(d) : 1.;
                const double coverage = d < 0 || v < 0 ? 0 : 1. - depth * (1. - ramp(-aa, aa, distance));
                const int alpha = actor[i + 3], raw = whole[i + 3];
                error = std::max(error, std::abs(int(std::lround(raw * coverage)) - alpha));
                if (raw >= 192 && d > .01 && v > .01) {
                    held += alpha >= 180 && coverage > .9;
                    hidden += !alpha && distance < -aa;
                    if (v < lip - aa && back[i + 3] > 165 && flap[i + 3] < 20 &&
                        (entering ? depth > .75 && alpha > 180 : d < lipEnd - aa && alpha > 0)) {
                        ++through;
                        if (entering) {
                            const double shade = depth * ramp(0., .15, lip) *
                                                 (.72 + .28 * std::exp2(-std::abs(distance) * 12.));
                            constexpr double tint[]{.408, .306, .37}, bounce[]{.055, .017, .024};
                            for (int c = 0; c != 3; ++c) {
                                const double base = whole[i + c];
                                const double dimmed = base * tint[c] + raw * bounce[c];
                                const int expected = int(std::lround(base + shade * (dimmed - base)));
                                tone = std::max(tone, std::abs(expected - actor[i + c]));
                            }
                        }
                    }
                }
                for (int ch = 0; ch < 4; ++ch) {
                    const double middle = actor[i + ch] + back[i + ch] * (1. - alpha / 255.);
                    const double composite = flap[i + ch] + middle * (1. - flap[i + 3] / 255.);
                    peak = std::max(peak, std::abs(int(std::lround(composite)) - int(actual[i + ch])));
                }
            }
        std::printf("Corner %s %+d %.0f%%: %d held, %d hidden, %d in pocket, mask %d, stack %d\n",
                    entering ? "in" : "out", side, 100 * k, held, hidden, through, error, peak);
        check(held > 15 && (entering ? through > 15 : hidden > 15 && through == 0),
              "missing shaded entry or stray exit pixels");
        check(tone <= 3, "pet was not shaded inside the opening");
        check(error <= 2 && peak <= 3, "corner cut or paint order mismatch");
        check(f.anchor.x == original.x && f.anchor.y == original.y, "shifted stationary corner");
        auto blocked = f;
        blocked.cover = std::make_shared<vector<SCDisplay>>(
            1, SCDisplay{f.anchor.x - 450, f.anchor.y - 450, 900, 900});
        check(!ink(draw(cat, blocked, p, k)), "pocket, animal or flap leaked over a window");
        check(maxStep(actual, draw(cat, f, p, k)) <= 2, "restored frame after window moved");
    }

    void pivot(const Cat &cat) {
        Wander::Frame f;
        f.move = Wander::Under;
        f.sink = f.ripple = 1;
        f.size = 118;
        f.age = 2.3;
        f.direction = -.0001;
        auto a = draw(cat, f);
        f.direction = .0001;
        auto b = draw(cat, f);
        const auto peak = maxStep(a, b);
        std::printf("Near-zero pivot, %d visible pixels, peak channel difference %d\n", ink(a), peak);
        check(ink(a) > 900 && peak <= 2, "same-edge turn should blend smoothly");
        f.direction = 1;
        const auto still = draw(cat, f);
        f.beat += 1.42;
        auto step = draw(cat, f);
        int varied = 0;
        for (size_t p = 3; p < step.size(); p += 4)
            varied += std::abs(int(still[p]) - step[p]) > 3;
        check(varied > 200, "feet do not move with the stride");
    }
};

// Same route, contact layer and visibility threshold as the Mac check.
// Ignore the outer 68 pixels so the corner alone cannot pass the test.
void shortTail(Studio &studio) {
    const auto dog = pet(L"Biscuit");
    check(sc_tail_joints(dog->motion()) == 6 && sc_paper_prick_ears(dog->model), "Biscuit profile");
    const SCDisplay room{0, 0, 640, 360};
    const Size size{530, 514};
    auto canvas = studio.canvas(size);
    check(canvas && canvas->page, "2x paper surface");
    int weakest = size.wide * size.high, samples = 0;
    for (int side : {-1, 1}) {
        const SCPoint start{640 * (.5 + .14 * side), .63 * 360};
        Wander route(1207);
        route.setPet(L"Biscuit");
        route.start(room, 106, start, side, dog->motion());
        route.observe({}, 0);
        route.tryMove(Wander::Dive);
        int frames = 0;
        for (int n = 0; n < 900; ++n) {
            auto f = route.advance(1. / 60, 1., start, {}, true);
            if (f.move == Wander::Under) break;
            if (f.move != Wander::Dive || f.elapsed < 1.66 || f.elapsed > 2.02) continue;
            check(f.direction == side, "entered requested edge");
            const auto motion = sc_roam_paper(f);
            f.size *= 2;
            f.pace *= 2;
            const auto frame = [&] {
                studio.clear(*canvas);
                auto stance = f;
                stance.direction = motion.heading;
                const auto data = paperLayers(f, motion, {132.5, 155}, 2);
                check(studio.paper(*canvas, data, {0, 0, 530, 514}, *dog, stance), "2x back layer");
                return read(studio, *canvas);
            };
            const auto actual = frame();
            f.ripple = 0;
            const auto empty = frame();
            int visible = 0;
            for (size_t i = 3; i < actual.size(); i += 4) {
                const double x = (i / 4) % size.wide + .5 - .5 * size.wide;
                if (x * side < .94 * f.size - 68 && int(actual[i]) > int(empty[i]) + 10)
                    ++visible;
            }
            weakest = std::min(weakest, visible);
            ++frames;
        }
        check(frames >= 20, "short tail sample count on this side");
        samples += frames;
    }
    std::printf("Short tail at 2x: %d frames, minimum footprint %d\n", samples, weakest);
    check(weakest > 1000, "short tail left an empty gap at the fold");
}

void preview(Studio &studio, const fs::path &out, bool panel, double scale) {
    const Size size{int(std::lround((panel ? 380 : 862) * scale)),
                    int(std::lround((panel ? 616 : 541) * scale))};
    auto page = studio.canvas(size);
    check(page && page->page, "Settings surface");
    Prefs settings;
    settings.sound = false;
    settings.modelDirectory = (out / L"Private").wstring();
    settings.cat = panel ? L"Biscuit" : L"Shadow";
    const auto before = settings.sight.roam;
    House house;
    house.preview = true;
    Pages pages(studio, settings, house);
    pages.ui.reduced = false;
    pages.turn(Page::Settings);
    const auto folder = out / (panel ? L"Panel" : L"Window");
    check(fs::create_directory(folder), "new preview directory");
    double t = 4;
    const auto frame = [&]() {
        pages.draw(*page, scale, t += .065, panel ? Where::Panel : Where::Window, panel);
        check(pages.isFine(), "Settings paint");
    };
    const auto use = [&](Id key) {
        check(pages.ui.assist(key, true), "accessible command");
        frame();
        frame();
    };
    frame();
    frame();
    use(Ui::choiceKey(id("settings topics"), panel ? 3 : 2));
    check(pages.topic == 3, "Apps");
    use(id("open free roam"));
    check(pages.aiming && pages.gamesTab == 1, "Free Roam");
    const Id hide = id("roam demo", 3);
    use(hide);
    check(pages.spareDemo == Wander::Dive, "request Hide");
    struct Moment {
        int action;
        double when;
        const wchar_t *name;
    };
    const Moment moments[] = {{Wander::Dive, .78, L"01-Lift"},     {Wander::Dive, 1.24, L"02-Slip"},
                              {Wander::Dive, 1.61, L"03-Duck"},     {Wander::Under, .82, L"04-Travel"},
                              {Wander::Under, 2.14, L"05-Middle"}, {Wander::Emerge, .54, L"06-Peek"},
                              {Wander::Emerge, .93, L"07-Look"},   {Wander::Emerge, 1.56, L"08-Step"}};
    size_t n = 0;
    int side = 0;
    for (int i = 0; i < 480 && n < std::size(moments); ++i) {
        frame();
        const auto f = pages.previewRoam();
        if (f.move != moments[n].action || f.elapsed < moments[n].when)
            continue;
        if (n == 1)
            check(f.fold > .9, "sample windows left the corner blocked");
        if (!n)
            side = f.direction < 0 ? -1 : 1;
        if (f.move == Wander::Emerge)
            check(f.direction * side < 0, "reappear on the far side");
        if (f.move == Wander::Under)
            check(f.sink == 1 && f.fold == 0, "only the raised wallpaper");
        save(folder / (wstring(moments[n].name) + L".png"), read(studio, *page), size);
        ++n;
    }
    check(n == std::size(moments), "all Settings phases");
    use(hide);
    check(!pages.previewRoam().underground() || pages.previewRoam().elapsed < .25,
          "replay resets route");
    use(id("roam switch", 4));
    check(!settings.sight.roam.wallpaper && !pages.ui.assist(hide, true), "Hide disabled");
    use(id("roam switch", 4));
    use(hide);
    pages.ui.reduced = true;
    frame();
    check(!pages.ui.assist(hide, true) && !pages.previewRoam().underground(),
          "reduced motion suspends Hide");
    pages.ui.reduced = false;
    settings.tricks = false;
    frame();
    check(!pages.ui.assist(hide, true), "Little tricks off");
    settings.tricks = true;
    settings.enabled = false;
    frame();
    check(!pages.ui.assist(hide, true) && settings.sight.roam == before, "pause and restoration");
    std::printf("Settings %s %.0f%%: %zu landmarks, repeat, opt-out, pause, reduced motion\n",
                panel ? "panel" : "window", scale * 100, n);
}

// Render only the lower corner at 2x density. A vertical curtain or a
// detached cheek cannot pass: one connected strip of actual fur must
// cross the opening below a visible rim. The measurements deliberately
// use the picture rather than the equation that generated it.
struct Passage {
    static constexpr Size extent{248, 260};
    Studio &studio;
    Ui ui;
    std::shared_ptr<Studio::Canvas> page;
    int frames = 0, run = 0, longest = 0, at114 = 0, maximum = 0;
    explicit Passage(Studio &s) : studio(s), ui(s), page(s.canvas(extent)) {
        check(page && page->page, "2x entry crop");
    }
    void sample(const Cat &cat, Wander::Frame f, SCPortrait pose, int step, double time) {
        check(!f.ripple && !f.play, "only the real body can count towards entry");
        f.size *= 2;
        f.pace *= 2;
        f.air *= 2;
        pose.span *= 2;
        for (int n = 0; n < pose.markCount; ++n) {
            auto &m = pose.marks[n];
            m.at.x *= 2;
            m.at.y *= 2;
            m.size *= 2;
        }
        const auto px = f.size;
        const Spot root{(f.direction < 0 ? .94 * px : extent.wide - .94 * px) / 2,
                        (extent.high - .38 * px) / 2};
        studio.clear(*page);
        ui.begin(*page, 2, time, {});
        check(drawWander(ui, cat, pose, f, root, {0, 0, extent.wide / 2., extent.high / 2.}) &&
                  ui.end(), "pet and opening");
        const auto crossing = read(studio, *page);
        studio.clear(*page);
        auto data = paperLayers(f, sc_roam_paper(f), root, 2);
        const RECT clip{0, 0, extent.wide, extent.high};
        check(studio.paper(*page, data, clip, cat, f), "empty arch");
        data.edge[2] = 1;
        check(studio.paper(*page, data, clip, cat, f), "empty rim");
        const auto empty = read(studio, *page);
        const auto at = [&](int x, int y) {
            const auto column = f.direction < 0 ? x : extent.wide - 1 - x;
            return 4 * ((extent.high - 1 - y) * extent.wide + column);
        };
        const int inner = int(.37 * px), outer = int(.70 * px);
        int hem = 0, rows = 0;
        for (int y = int(.48 * px); y <= int(1.1 * px); ++y) {
            const int p = at(inner, y);
            bool lit = true;
            for (int c = 0; c < 3; ++c)
                lit &= crossing[p + c] > 155 && empty[p + c] > 155;
            if (lit) hem = y;
        }
        if (hem > int(.48 * px)) {
            for (int y = int(.23 * px); y < hem; ++y) {
                const auto p = at(inner, y);
                if (empty[p + 3] < 150 || std::max({empty[p], empty[p + 1], empty[p + 2]}) >= 135)
                    continue;
                bool spans = true;
                for (int x = inner; x <= outer && spans; ++x) {
                    const auto base = at(x, y);
                    spans = false;
                    for (int c = 0; c < 3; ++c)
                        spans |= std::abs(int(crossing[base + c]) - empty[base + c]) > 8;
                }
                rows += spans;
            }
        }
        ++frames;
        if (step == 114) at114 = rows;
        maximum = std::max(maximum, rows);
        run = rows >= 6 ? run + 1 : 0;
        longest = std::max(longest, run);
    }
    void confirm(const wchar_t *name) const {
        std::printf("Passage %s: %d frames, %d rows at 114, %d peak, %d consecutive\n",
                    narrow(name).c_str(), frames, at114, maximum, longest);
        check(frames >= 23 && at114 >= 6 && longest >= 8, "pet must cross beneath the raised edge");
    }
};

// The moving lip can cover the middle of a paw or tail before its edge.
// Count disconnected ink as a contact only when it meets the rim and
// every pixel still hugs it. This probe uses a one-pixel-per-point target.
int separateInk(Pixels &actor, const Pixels &front, Size view, int &contact) {
    int largest = 0, stray = 0;
    bool largestTouches = false;
    const auto classify = [&](int count, bool touches) {
        if (touches) contact = std::max(contact, count);
        else stray = std::max(stray, count);
    };
    vector<int> group;
    for (int i = 0; i < view.wide * view.high; ++i) {
        auto take = [&](int pixel) {
            const int a = 4 * pixel + 3;
            if (int(actor[a]) * (255 - front[a]) < 96 * 255) return;
            actor[a] = 0;
            group.push_back(pixel);
        };
        group.clear();
        take(i);
        for (size_t next = 0; next < group.size(); ++next) {
            const int pixel = group[next], x = pixel % view.wide, y = pixel / view.wide;
            for (int j = std::max(0, y - 1); j <= std::min(view.high - 1, y + 1); ++j)
                for (int k = std::max(0, x - 1); k <= std::min(view.wide - 1, x + 1); ++k)
                    take(j * view.wide + k);
        }
        if (group.empty()) continue;
        int nearest = 4, furthest = 0;
        for (int pixel : group) {
            int delta = 0;
            while (delta < 4 && pixel >= 0 && front[pixel * 4 + 3] < 128) {
                pixel -= view.wide;
                ++delta;
            }
            if (pixel < 0) delta = 4;
            nearest = std::min(nearest, delta);
            furthest = std::max(furthest, delta);
            if (furthest > 3) break;
        }
        const bool touches = nearest <= 1 && furthest <= 3;
        const int count = int(group.size());
        if (count > largest) {
            classify(largest, largestTouches);
            largest = count;
            largestTouches = touches;
        } else
            classify(count, touches);
    }
    return stray;
}

void testSeparation() {
    const Size size{32, 16};
    Pixels mask(4 * size.wide * size.high);
    const auto at = [&](int x, int y) { return 4 * (y * size.wide + x) + 3; };
    for (int x = 0; x < size.wide; ++x)
        mask[at(x, 2)] = 255;
    for (int offset : {0, 1, 6}) {
        Pixels pet(mask.size());
        for (int x = 0; x < 10; ++x)
            for (int y = 3; y < 13; ++y) pet[at(x, y)] = 255;
        for (int x = 16; x < 24; ++x)
            for (int y = 3; y < 5; ++y) pet[at(x, y + offset)] = 255;
        int contact = 0;
        const int floating = separateInk(pet, mask, size, contact);
        check(offset ? (floating == 16 && !contact) : (!floating && contact == 16),
              "distinguish a tip behind the lip from a floating one");
    }
}

void tour(Studio &studio, const fs::path &out, const wchar_t *name, int direction) {
    const auto cat = pet(name);
    Engine engine(*cat);
    const Size size{640, 360};
    const paperTest::Crossing flight(*cat, direction);
    const auto height = flight.height;
    const auto screen = flight.screen;
    auto canvas = studio.canvas(size);
    check(canvas && canvas->page, "landscape target");
    Ui ui(studio);
    Stage stage(studio);
    const auto folder = out / name;
    check(fs::create_directory(folder), "new sequence directory");
    int shots[3]{}, transitions = 0, least = size.wide * size.high;
    Passage passage(studio);
    int tipFrames = 0, worstIsland = 0, worstStep = -1, contact = 0;
    constexpr double phases[]{.12, .29, .38, .49, .67, .88};
    for (int i = 0; i <= flight.end; ++i) {
        const auto &f = flight.ticks[i];
        const double clock = i / 60.;
        SCPortrait pose{};
        auto options = sc_defaults();
        options.size = height;
        auto model = poseWander(engine.model, f, options, clock, pose);
        if (!f.underground()) continue;
        const int state = f.move - Wander::Dive;
        check(state >= 0 && state < 3, "phase");
        const auto travel = sc_roam_paper(f);
        check(std::isfinite(travel.dx + travel.dy + travel.pinch + travel.tread + travel.pressureX),
              "finite motion");
        check(std::abs(f.anchor.x - model.anchor.x) < .01 && std::abs(f.anchor.y - model.anchor.y) < .01,
              "animation must preserve the desktop anchor");
        const auto root = Spot{f.anchor.x - screen.left, f.anchor.y - screen.top};
        if (state != 1) {
            const auto edge = state == 0 ? direction : -direction;
            check(std::abs(root.x + f.direction * height * .94 - (edge < 0 ? 0 : size.wide)) < .01 &&
                      std::abs(root.y + .38 * height - size.high) < .01, "corner drift");
            check(std::abs(travel.dx) < .94 && std::abs(travel.dy) < .38, "actor ran off the display");
        } else {
            check(f.clip == SCWalk && f.sink == 1 && !f.fold, "walk below the sheet");
            if (i > flight.first[1]) {
                const auto &prev = flight.ticks[i - 1];
                const auto distance = std::abs(f.anchor.x - prev.anchor.x);
                const double cycle = (f.beat - prev.beat) / (2 * pi);
                check(cycle >= 0 && std::abs(cycle * .88 * f.size - distance) < .001,
                      "paw travel disconnected from horizontal movement");
            }
        }
        // Compare the real image against the back and front alone throughout
        // the transfer. A dark pocket underneath the pet can be almost opaque,
        // so include colour as well as alpha. Preserve the original corner.
        if ((state == 0 && f.elapsed >= .8 && f.elapsed <= 2.33) ||
            (state == 2 && f.elapsed <= 1.7)) {
            studio.clear(*canvas);
            ui.begin(*canvas, 1, clock, {});
            check(drawWander(ui, *cat, pose, f, root, {0, 0, 640, 360}) && ui.end(), "corner handover");
            const auto actual = read(studio, *canvas);
            studio.clear(*canvas);
            auto data = paperLayers(f, travel, root, 1);
            data.travel[1] = 0;
            const RECT bounds{0, 0, size.wide, size.high};
            check(studio.paper(*canvas, data, bounds, *cat, f), "empty pocket");
            data.edge[2] = 1;
            check(studio.paper(*canvas, data, bounds, *cat, f), "empty flap");
            const auto empty = read(studio, *canvas);
            int visible = 0;
            for (size_t at = 0; at < actual.size(); at += 4) {
                for (size_t ch = 0; ch < 4; ++ch) {
                    if (std::abs(int(actual[at + ch]) - empty[at + ch]) > 8) {
                        ++visible;
                        break;
                    }
                }
            }
            least = std::min(least, visible);
            if (visible < 500)
                std::fprintf(stderr, "Gap %s state %d at %.4f s: %d pixels\n", narrow(name).c_str(),
                             state, f.elapsed, visible);
            check(visible >= 500, "only the fold was visible");
            ++transitions;
            const int step = i - flight.start;
            if (state == 0 && f.elapsed >= .90 && f.elapsed <= 1.30)
                passage.sample(*cat, f, pose, step, clock);
            if (state == 0 && step >= 132 && step <= 146) {
                studio.clear(*canvas);
                check(studio.paper(*canvas, data, bounds, *cat, f), "roll over trailing tail");
                const auto roll = read(studio, *canvas);
                studio.clear(*canvas);
                data.edge[2] = 0;
                check(studio.paperPet(*cat, pose, *canvas, root.x + travel.dx * height,
                                      root.y + travel.dy * height, bounds, data), "lowered tail");
                auto body = read(studio, *canvas);
                const int island = separateInk(body, roll, size, contact);
                if (island > worstIsland) {
                    worstIsland = island;
                    worstStep = step;
                }
                ++tipFrames;
            }
            if (state == 2 && i == flight.sample(2, 2. / 3.)) {
                // A tail used to reappear by itself at d = pinch, v = .59
                // while the rest of the animal was still clearing the flap.
                check(std::abs(f.elapsed - 2.15 * 2. / 3.) < .009 && f.sink > .075,
                      "late return fixture");
                data.edge[2] = 0;
                studio.clear(*canvas);
                check(studio.paperPet(*cat, pose, *canvas, root.x + travel.dx * height,
                                      root.y + travel.dy * height, bounds, data), "late return actor");
                const auto isolated = read(studio, *canvas);
                const auto lift = travel.curl * (1. + .39 * ramp(.08, .36, f.sink));
                int shown = 0, stray = 0;
                for (int y = 0; y < size.high; ++y) {
                    const double v = .38 - (y + .5 - root.y) / height;
                    const double edge = travel.pinch * (1.24 - .24 * std::clamp(v / lift, 0., 1.));
                    for (int x = 0; x < size.wide; ++x) {
                        if (isolated[4 * (size.wide * y + x) + 3] <= 2) continue;
                        const double d = .94 - f.direction * (x + .5 - root.x) / height;
                        stray += d < edge - std::max(.008, 1. / height) || v < 0.;
                        ++shown;
                    }
                }
                std::printf("Late return %s: %d visible, %d beyond the diagonal\n",
                            narrow(name).c_str(), shown, stray);
                check(lift > .59 && shown > 500 && !stray, "tail slipped through paper");
            }
        }
        auto &number = shots[state];
        if (number >= 6 || i != flight.sample(state, phases[number]))
            continue;
        const auto id = 6 * state + number++;
        studio.clear(*canvas);
        ui.begin(*canvas, 1, clock, {});
        check(drawWander(ui, *cat, pose, f, root, {0, 0, 640, 360}) && ui.end(), "paper pose");
        const auto copy = read(studio, *canvas);
        check(ink(copy) > 30, "vanishing pose");
        // Read the same frame on the private desktop renderer, including
        // the real negative display origin and clipped transparency.
        bool painted = false;
        for (int attempt = 0; attempt < 4 && !painted; ++attempt) {
            const auto began = now();
            painted = stage.show(*cat, pose, model, 1, screen, false, true, 0, &f);
            check(!IsWindowVisible(stage.handle()), "offscreen surface became visible");
            if (!painted) {
                const double seconds = now() - began;
                const bool pending = !studio.overlayReady();
                std::printf("Offscreen %s frame %d attempt %d: %.1f ms, pending %d, device lost %d\n",
                            narrow(name).c_str(), id, attempt + 1, seconds * 1000, pending, studio.lost());
                check(!studio.lost() && (pending || seconds >= .045), "overlay refused a frame");
                const double until = now() + .5;
                while (!studio.overlayReady() && now() < until)
                    Sleep(2);
            }
        }
        check(painted, "overlay readback missed all four deadlines");
        Size used{};
        POINT corner{};
        size_t stride = 0;
        const auto *bits = stage.pixels(used, corner, stride);
        check(bits && stride >= size_t(used.wide) * 4, "private bitmap readback");
        int pixels = 0, outliers = 0;
        for (int y = 0; y < size.high; y++)
            for (int x = 0; x < size.wide; x++) {
                const int tx = x + int(screen.left) - corner.x, ty = y + int(screen.top) - corner.y;
                const auto alpha = tx < 0 || ty < 0 || tx >= used.wide || ty >= used.high
                                       ? 0
                                       : int(bits[ty * stride + tx * 4 + 3]);
                pixels += alpha > 2;
                outliers += std::abs(alpha - int(copy[(y * size.wide + x) * 4 + 3])) > 8;
            }
        check(pixels > 30 && outliers < std::max(14, pixels / 35),
              "desktop and Settings agree on silhouette");
        studio.clear(*canvas);
        ui.begin(*canvas, 1, clock, {});
        studio.rooms.view(ui, {0, 0, 640, 360}, RoomArt::Orchard, direction > 0);
        check(drawWander(ui, *cat, pose, f, root, {0, 0, 640, 360}) && ui.end(), "review background");
        save(folder / (std::to_wstring(100 + id) + L".png"), read(studio, *canvas), size);
    }
    const auto &ticks = flight.count;
    check(ticks[0] >= 152 && ticks[0] <= 155 && ticks[2] >= 128 && ticks[2] <= 131,
          "entry and exit timing at 60 Hz");
    check(shots[0] == 6 && shots[1] == 6 && shots[2] == 6, "all 18 contact samples");
    check(transitions >= 190, "both seam transitions sampled");
    passage.confirm(name);
    std::printf("Tail %s: %d frames, largest stray %d pixels, step %d, rim contact %d\n",
                narrow(name).c_str(), tipFrames, worstIsland, worstStep, contact);
    check(tipFrames == 15 && worstIsland <= 8, "detached tail segment");
    std::printf("Seam %s: %d frames, at least %d pixels beyond the empty curl\n",
                narrow(name).c_str(), transitions, least);
    std::printf("PASS %s side %+d, tail %d, %d + %d + %d frames, 18 matched private views\n",
                narrow(name).c_str(), direction, sc_tail_joints(cat->motion()), ticks[0], ticks[1],
                ticks[2]);
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    if (argc != 3 || std::wcscmp(argv[1], L"--review"))
        return 2;
    Stage::offstage = true;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 2;
    try {
        const fs::path out(argv[2]);
        check(out.is_absolute() && fs::create_directories(out), "use a fresh test folder");
        auto studio = Studio::open();
        check(bool(studio), "D3D initialization");
        {
            const auto cat = pet(L"Shadow");
            Patch patch(*studio);
            patch.transfers(*cat);
            patch.reuse(*cat);
            for (int side : {-1, 1}) {
                patch.arch(*cat, side);
                patch.cornerEnd(*cat, side);
                patch.covers(*cat, side, false);
                patch.covers(*cat, side, true);
                for (bool entering : {false, true})
                    for (double scale : {1., 1.25, 2.})
                        patch.position(*cat, side, entering, scale);
            }
            patch.pivot(*cat);
            patch.profiles(out);
        }
        testSeparation();
        shortTail(*studio);
        tour(*studio, out, L"Shadow", -1);
        tour(*studio, out, L"Biscuit", 1);
        tour(*studio, out, L"Clover", -1);
        preview(*studio, out, false, 1);
        preview(*studio, out, true, 1.5);
        studio.reset();
        CoUninitialize();
        std::printf("PASS %d wallpaper checks, %d readbacks, no desktop session\n", checks, renders);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
    return 0;
}
