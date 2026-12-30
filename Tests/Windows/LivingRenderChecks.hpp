#pragma once
// Offscreen only. Living.exe supplies the complete private test library.
// No desktop, live profile, clipboard or input is used by these checks.
#include "PetFiles.hpp"
#include "PetFraming.hpp"
#include "PhotoLens.hpp"
#include "RenderComparison.hpp"
#include <filesystem>
#include <set>
#include <stdexcept>

namespace win::living_render {
using Pixels = vector<uint8_t>;
struct Camera {
    static constexpr int side = 160, guard = 12, tile = side + 2 * guard;
    Studio &studio;
    std::filesystem::path folder;
    photo::Image target;
    std::string subject;
    int checks = 0, draws = 0, clearance = side;

    Camera(Studio &s, const wstring &directory)
        : studio(s), folder(directory), target(s.canvas({tile, tile})) {
        check(target && target->page, "offscreen canvas");
        if (!folder.empty())
            std::filesystem::create_directories(folder);
    }
    void check(bool pass, const char *what) {
        if (!pass)
            throw std::runtime_error("Living render " + subject + ": " + what);
        ++checks;
    }
    CatRef pet(const wchar_t *name) {
        const auto *file = CatFile::named(name);
        const auto cat = file ? file->open() : nullptr;
        check(cat && cat->name == name && cat->model && !cat->imported, "missing catalog pet");
        return cat;
    }
    CatRef apply(const CatRef &base, const CreatorDesign &art, Finish finish = {}) {
        check(art.valid(), "invalid design fixture");
        finish.creator = CreatorRef(art);
        const auto cat = dressed(base, finish);
        check(cat && cat->finish == finish, "design application");
        return cat;
    }
    void save(const wstring &file, const Pixels &pixels, int w, int h) {
        if (folder.empty())
            return;
        const auto png = encode(pixels.data(), w, h);
        check(!png.empty(), "QA sheet encoding");
        exchange::saveBytes((folder / (file + L".png")).wstring(), png.data(), png.size(), true);
    }
    Pixels read(Studio::Canvas &image) {
        const auto size = image.size;
        Pixels pixels(size_t(size.wide) * size.high * 4);
        check(studio.read(image, size, pixels.data(), size.wide * 4), "readback");
        return pixels;
    }
    Pixels draw(const Cat &cat, int clip = SCIdle, double yaw = 0, double phase = .085,
                FrameSelection pin = {}, bool inspect = true) {
        Framing framing;
        framing.look(cat, clip, yaw);
        SCPortrait pose{};
        sc_model_portrait(cat.motion(), clip, phase, yaw, side * framing.scale, &pose);
        pose.markCount = pose.poolCount = 0;
        pose.impactAlpha = 0;
        const auto input = pose;
        studio.clear(*target);
        check(studio.draw(cat, pose, *target, guard + side * framing.middle.x,
                          guard + side * framing.middle.y, false, true, nullptr, true, SCArtNone, pin),
              "skinning pass");
        check(input.boneCount == 48 && !std::memcmp(&input, &pose, sizeof pose), "shared pose changed");
        ++draws;
        if (!inspect)
            return {};
        auto image = read(*target);
        int solid = 0, margin = tile;
        for (int y = 0; y < tile; ++y)
            for (int x = 0; x < tile; ++x) {
                if (image[4 * (y * tile + x) + 3] < 160)
                    continue;
                ++solid;
                margin = std::min({margin, x, y, tile - 1 - x, tile - 1 - y});
            }
        check(solid > 340, "empty silhouette");
        clearance = std::min(clearance, margin - guard);
        if (margin < guard)
            std::fprintf(stderr, "Clipping %s clip %d yaw %.3f margin %d\n", subject.c_str(), clip, yaw,
                         margin - guard);
        check(margin >= guard, "outside editor tile");
        return image;
    }
    void same(const Pixels &a, const Pixels &b, const char *why) {
        const ThumbnailDifference diff(a, b, tile);
        // MSAA can vary a handful of color samples on native hardware. The
        // silhouette is always exact and software draws must be identical.
        check(!diff.alpha && diff.distinct <= 4 && diff.total <= 256 &&
                  (studio.chip() != L"the processor" || !diff.total),
              why);
    }
    void changed(const Pixels &a, const Pixels &b, int minimum, const char *why) {
        const ThumbnailDifference diff(a, b, tile);
        if (diff.distinct < minimum)
            std::fprintf(stderr, "%s: %d changed pixels, expected %d\n", why, diff.distinct, minimum);
        check(diff.distinct >= minimum, why);
    }
};

// Each row contains three pets with a front, three-quarter and side or
// reverse view each. Preserve the catalog order for visual comparisons.
inline void catalog(Camera &c) {
    constexpr int side = Camera::side, tile = Camera::tile, guard = Camera::guard;
    constexpr int cols = 9, rows = 7, perSheet = cols * rows / 3;
    Pixels sheet(c.folder.empty() ? 0 : size_t(cols * rows * side * side * 4));
    std::set<int> families;
    int count = 0, sheets = 0;
    for (const auto &file : CatFile::all()) {
        c.subject = narrow(file.name);
        const auto cat = c.pet(file.name.c_str());
        families.insert(cat->family);
        const auto mesh = sc_model_mesh(cat->model);
        const vector<SCVertex> original(mesh.vertices, mesh.vertices + mesh.vertexCount);
        const auto initial = cat->finish;
        CreatorDesign edit;
        edit.expressions.style[FaceArt::Eyes] = 1 + count % 3;
        if (count % 4 == 1)
            edit.expressions.style[FaceArt::Mouth] = 1 + count % 3;
        auto &d = edit.detail;
        d.eyeL = 1 + count % 5;
        d.eyeR = 1 + (count + 2) % 5;
        d.pupil = (count / 5) % 5;
        d.brow = 1 + count % 4;
        d.lash = count % 4;
        d.earL = 1 + (count / 3) % 4;
        d.earR = 1 + (count / 7) % 4;
        d.lengthL = count % 2 ? 56 : -37;
        d.lengthR = count % 2 ? -24 : 48;
        d.tiltR = 46;
        d.tiltL = -24;
        d.fur = 48;
        d.earTufts = count % 3 ? 0 : 74;
        d.cheekTufts = count % 2 ? 58 : 0;
        d.mane = count % 4;
        d.hair = 1 + (count / 4) % 4;
        const int mount = 1 + count % 4;
        d.bounce = 76;
        edit.parts.push_back({mount, SCWearBase, 0x277e87});
        d.decals.push_back({mount, count % 4, 0, 0, 125, 0xffbb3a});
        const auto made = c.apply(cat, edit);
        const double angles[]{0, -.78, mount == SCWearBackpack ? pi : 1.18};
        const int clips[]{SCIdle, SCWalk, SCMeow};
        constexpr double times[]{.085, .31, .42};
        for (int j = 0; j < 3; ++j) {
            const auto out = c.draw(*made, clips[j], angles[j], times[j]);
            if (sheet.empty())
                continue;
            const int cell = (count % perSheet) * 3 + j;
            for (int y = 0; y < side; ++y)
                for (int x = 0; x < side; ++x) {
                    const auto *src = out.data() + 4 * ((guard + y) * tile + guard + x);
                    const int row = (cell / cols) * side + y;
                    auto *dst = sheet.data() + 4 * (row * cols * side + (cell % cols) * side + x);
                    const int bg = (count % 2) ? 214 : 238;
                    for (int k = 0; k < 3; ++k)
                        dst[k] = uint8_t(std::min(255, src[k] + bg * (255 - src[3]) / 255));
                    dst[3] = 255;
                }
        }
        c.check(cat->finish == initial &&
                    !std::memcmp(original.data(), mesh.vertices, sizeof(SCVertex) * original.size()),
                "catalog geometry mutated");
        const auto stats = c.studio.cacheUsage();
        c.check(stats.bodies <= 4 && stats.coats <= 10, "bounded body and outfit cache");
        ++count;
        if (count % perSheet == 0 || size_t(count) == CatFile::all().size()) {
            const int used = 1 + (count - 1) % perSheet;
            c.save(L"Living-Pets-" + std::to_wstring(++sheets), sheet, cols * side,
                   ((used * 3 + cols - 1) / cols) * side);
            std::fill(sheet.begin(), sheet.end(), 0);
            std::printf("Living render: %d pets, %d views, margin %d px\n", count, count * 3,
                        c.clearance);
        }
    }
    c.check(count == 109 && families.size() == 14, "109 stock pets and 14 families");
}

inline void reuse(Camera &c) {
    c.subject = "three actors";
    const CatRef base[]{c.pet(L"Shadow"), c.pet(L"Biscuit"), c.pet(L"Clover")};
    std::array<CatRef, 3> cast;
    for (int i = 0; i < 3; ++i) {
        CreatorDesign d;
        d.expressions.style[FaceArt::Eyes] = -1;
        for (int j = 0; j < 3; ++j) {
            auto f = FaceArt::starter(FaceArt::Eyes, i == 0);
            auto strokes = f.lines();
            strokes[1].color = 0x445566 + i * 0x330000 + j * 0x002200;
            f.replace(std::move(strokes));
            d.expressions.frames[FaceArt::Eyes].push_back(std::move(f));
        }
        d.detail.hair = 1 + i;
        d.detail.earL = 1 + i;
        d.detail.bounce = 68;
        d.parts.push_back({SCWearCollar, SCWearBase, 0xb4475e});
        d.parts.push_back({SCWearCollar, SCWearHeart, 0xffd468});
        cast[i] = c.apply(base[i], d);
    }
    auto tick = [&](int n) {
        for (int i = 0; i < 3; ++i)
            c.draw(*cast[i], SCWalk, .1 * i, std::fmod(n * .071, 1.), {FaceArt::Eyes, n % 3}, n < 3);
    };
    for (int i = 0; i < 3; ++i)
        tick(i);
    const auto warm = c.studio.cacheUsage();
    for (int i = 3; i < 15; ++i)
        tick(i);
    const auto end = c.studio.cacheUsage();
    c.check(warm.bodies >= 3 && end.builds == warm.builds && end.rasters == warm.rasters,
            "three actors must reuse body buffers and authored frames");
    std::puts("PASS 36 warm draws of three actors and nine interchangeable eye frames without new coats "
              "or rasters");
}

inline void expressions(Camera &c) {
    c.subject = "v1-v4 changes";
    const auto cat = c.pet(L"Shadow");
    const auto plain = c.draw(*cat);
    CreatorDesign d;
    d.detail.eyeL = 5;
    d.detail.eyeR = 4;
    d.detail.pupil = 3;
    c.same(plain, c.draw(*c.apply(cat, d)), "dormant per-eye edits must leave stock eyes alone");
    d.expressions.style[FaceArt::Eyes] = 1;
    d.expressions.tints[FaceArt::Iris] = 0x159ed1;
    d.expressions.tints[FaceArt::OtherIris] = 0xe7a12e;
    const auto asymmetric = c.draw(*c.apply(cat, d));
    c.changed(plain, asymmetric, 30, "per-eye styles");
    std::swap(d.detail.eyeL, d.detail.eyeR);
    c.changed(asymmetric, c.draw(*c.apply(cat, d)), 8, "left and right cannot share a stale eye mesh");
    d = {};
    d.detail.brow = 2;
    d.detail.lash = 2;
    d.detail.browColor = 0xffcc56;
    c.changed(plain, c.draw(*c.apply(cat, d)), 4, "brows with native eyes");
    d = {};
    d.detail.hair = 2;
    d.detail.hairColor = 0xb13e4c;
    const auto crest = c.draw(*c.apply(cat, d));
    d.detail.hairColor = 0x35d5b6;
    c.changed(crest, c.draw(*c.apply(cat, d)), 10, "hair dye on a shared body");
    d = {};
    d.detail.earL = 4;
    d.detail.earR = 1;
    d.detail.lengthL = 88;
    d.detail.tiltR = 58;
    d.detail.earTufts = 75;
    d.detail.cheekTufts = 62;
    d.detail.mane = 1;
    d.detail.fur = 71;
    d.detail.furColor = 0xab8746;
    const auto fluffy = c.apply(cat, d);
    const auto groomed = c.draw(*fluffy);
    c.changed(plain, groomed, 80, "ear sculpt and fur");
    d.detail.furColor = 0x8535c4;
    c.changed(groomed, c.draw(*c.apply(cat, d)), 12, "tuft and mane dye");
    SCPortrait p{};
    sc_model_portrait(cat->motion(), SCIdle, .085, .1, 160, &p);
    Studio::Contact hit;
    c.check(c.studio.contact(*fluffy, p, true, hit) && hit.surface &&
                hit.topology == sc_paint_topology(cat->model),
            "sculpt keeps brush topology");
    c.check(c.studio.contact(*fluffy, p, false, hit) &&
                std::isfinite(hit.points.ears[0].y + hit.points.ears[1].y),
            "sculpted ear handles");
    c.studio.releaseContact();
    const auto dog = c.pet(L"Biscuit");
    CreatorDesign legacy;
    legacy.expressions.style = {2, 1, 3};
    legacy.parts.push_back({SCWearHat, SCWearBase, 0x35559f});
    const auto old = c.apply(dog, legacy);
    const auto face = c.draw(*old, SCMeow, .13, .47);
    auto mixed = legacy;
    mixed.expressions.style[FaceArt::Mouth] = -1;
    mixed.expressions.frames[FaceArt::Mouth] = {FaceArt::starter(FaceArt::Mouth, false)};
    mixed.detail.eyeL = 3;
    mixed.detail.brow = 1;
    mixed.detail.bounce = 90;
    const auto art = c.apply(dog, mixed);
    c.changed(face, c.draw(*art, SCMeow, .13, .47), 5, "drawn mouth and 3D eyes");
    c.same(face, c.draw(*old, SCMeow, .13, .47), "restore legacy facial features and wear");
    c.same(plain, c.draw(*cat), "restore stock geometry");
}

// Use newly dressed serials throughout. Reusing the original CatRef on
// removal would conceal a stale GPU face shared by two edits of one body.
inline void headwear(Camera &c) {
    c.subject = "hair visibility";
    const auto cat = c.pet(L"Shadow");
    CreatorDesign style;
    style.detail.hair = 3;
    style.detail.hairColor = 0x23c3ae;
    style.detail.brow = 2;
    style.detail.mane = 2;
    const auto saved = style.detail;
    constexpr int side = Camera::side, tile = Camera::tile, guard = Camera::guard;
    constexpr int cols = 6, rows = 3;
    Pixels sheet(c.folder.empty() ? 0 : cols * rows * side * side * 4);
    const auto view = [&](const CatRef &pet, int col, int row) {
        const auto frame = c.draw(*pet, SCIdle, (row - 1) * .79);
        if (!sheet.empty())
            for (int y = 0; y < side; ++y) {
                const auto *src = frame.data() + ((y + guard) * tile + guard) * 4;
                auto *dst = sheet.data() + ((row * side + y) * cols + col) * side * 4;
                std::copy_n(src, side * 4, dst);
            }
        return frame;
    };
    for (int row = 0; row < rows; ++row) {
        const double yaw = (row - 1) * .79;
        const auto before = view(c.apply(cat, style), 0, row);
        for (int i = 1; i <= 4; ++i) {
            Finish worn;
            auto design = style;
            if (i == 1)
                worn.hat = Hat::beanie;
            if (i == 2)
                design.parts.push_back({SCWearHat, SCWearBase, 0x375399});
            if (i == 3)
                worn.pieces[SCSetHead] = SCFlourishCheer;
            if (i == 4)
                design.parts.push_back({SCWearHat, SCWearStar, 0xffca44});
            const auto dressedPet = c.apply(cat, design, worn);
            c.check(dressedPet->finish.coversHair() == (i != 4), "hat or ornament classification");
            const auto actual = view(dressedPet, i, row);
            c.check(dressedPet->finish.creator->detail == saved, "saved haircut or dye changed");
            design.detail.hair = 0;
            const auto reference = c.draw(*c.apply(cat, design, worn), SCIdle, yaw);
            if (i != 4)
                c.same(actual, reference, "hair shows through a hat");
            else
                c.changed(actual, reference, 22, "a lone ornament should leave hair visible");
        }
        c.same(before, view(c.apply(cat, style), 5, row), "removing headwear restores the dyed hair");
    }
    // A hidden hairstyle may be the only reason to create a face kit. A
    // null kit is then the expected result and the remaining hat must draw.
    CreatorDesign hairOnly;
    hairOnly.detail.hair = 4;
    Finish cap;
    cap.hat = Hat::cap;
    c.same(c.draw(*c.apply(cat, hairOnly, cap)), c.draw(*dressed(cat, cap)),
           "covered hair with no other custom features");
    c.save(L"Living-Headwear", sheet, cols * side, rows * side);
    std::puts(
        "PASS ordinary, workshop and set hats, lone ornaments and restored dyed hair at three angles");
}

// Vary only the animation sample, holding the dog, posed jaw and all native
// matrices still. Accents may move while the native tongue stays untouched.
inline void accessories(Camera &c) {
    c.subject = "animated dog accessories";
    const auto dog = c.pet(L"Biscuit");
    CreatorDesign design;
    design.parts.push_back({SCWearHat, SCWearBase, 0x39428c});
    Finish finish;
    finish.face = Finish::Round;
    const auto old = c.apply(dog, design, finish);
    SCPortrait p{};
    sc_model_portrait(dog->motion(), SCMeow, .42, 0, 202, &p);
    p.markCount = p.poolCount = 0;
    p.expressionClip = SCRun;
    p.expressionPhase = .12;
    Studio::Contact hit;
    c.check(c.studio.contact(*old, p, false, hit, true) && hit.wear && hit.faceWidth > 1,
            "v2 accessory pick surface");
    design.detail.bounce = 100;
    design.detail.decals = {{SCWearBackpack, 0, 0, 0, 120, 0xffaa11},
                            {SCWearHat, 2, 0, 37, 150, 0xff2244}};
    const auto first = c.apply(dog, design, finish);
    c.check(c.studio.contact(*first, p, false, hit, true) && hit.wear && !hit.decals[0] &&
                hit.decals[1] && hit.pose.boneCount == SCBoneLimit,
            "dormant index and live hat handle");
    const auto anchor = *hit.decals[1];
    const auto *cached = hit.wear;
    c.check(c.studio.contact(*first, p, false, hit, true) && hit.wear == cached,
            "reuse active pick kit");
    SCPoint ink{};
    bool picked = false;
    for (double y : {0., 1., -1., 2., -2.})
        for (double x : {0., 1., -1., 2., -2.})
            if (!picked && hit.pickDecal(SCWearHat, {anchor.x + x, anchor.y + y}, ink))
                picked = true;
    c.check(picked && std::abs(ink.x) < 17 && std::abs(ink.y - 37) < 20,
            "mark projection maps back to a paintable accessory triangle");
    c.check(!hit.pickDecal(SCWearHat, {-10000, 10000}, ink) &&
                !hit.pickDecal(SCWearBackpack, anchor, ink),
            "off-mount and invisible hits rejected");
    constexpr int size = 320;
    const auto page = c.studio.canvas({size, size});
    c.check(page && page->page, "motion canvas");
    const auto render = [&](const Cat &actor) {
        const auto before = p;
        c.studio.clear(*page);
        c.check(c.studio.draw(actor, p, *page, 160, 242, false), "draw moving accessory");
        ++c.draws;
        c.check(!std::memcmp(&p, &before, sizeof p), "motion test input mutated");
        return c.read(*page);
    };
    const auto red = render(*first);
    design.detail.decals[1].color = 0x22ff84;
    const auto green = c.apply(dog, design, finish);
    const auto still = render(*green);
    int recolored = 0;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            if (std::hypot(x - 160 - anchor.x, y - 242 - anchor.y) > 12)
                continue;
            const auto i = 4 * (y * size + x);
            recolored += int(still[i + 1]) - int(red[i + 1]) > 50;
        }
    c.check(recolored > 5, "dye visible at projected decal anchor");
    p.expressionPhase = .66;
    const auto moved = render(*green);
    const ThumbnailDifference swing(still, moved, size);
    c.check(swing.distinct > 15, "accessory responds to the motion clock");
    int jawChanges = 0;
    const auto nose = projectFace(p, {160, 242}, dog->nose, -2.);
    c.check(bool(nose), "muzzle anchor");
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            if (std::abs(x - nose->x) > .32 * p.span ||
                std::abs(y - nose->y - .1 * p.span) > .21 * p.span)
                continue;
            const auto i = 4 * (y * size + x);
            jawChanges +=
                std::max({std::abs(int(still[i]) - moved[i]), std::abs(int(still[i + 1]) - moved[i + 1]),
                          std::abs(int(still[i + 2]) - moved[i + 2])}) > 24;
        }
    c.check(jawChanges <= 2, "animation leaked into the native tongue");
    p.expressionPhase = .12;
    const ThumbnailDifference rewind(still, render(*green), size);
    c.check(!rewind.alpha && rewind.distinct <= 6, "scrub back to the same phase");
    finish.hat = Hat::beanie;
    const auto covered = c.apply(dog, design, finish);
    c.check(c.studio.contact(*covered, p, false, hit, true) && !hit.wear && !hit.decals[1],
            "standard hat covers custom mount");
    c.check(c.studio.contact(*green, p, false, hit, true) && hit.wear && hit.decals[1],
            "removing standard hat restores decal");
    c.studio.releaseContact();
    Pixels sheet(c.folder.empty() ? 0 : size * size * 6 * 4);
    const auto show = [&](int slot, const Pixels &pixels) {
        if (sheet.empty())
            return;
        for (int y = 0; y < size; ++y) {
            const int to = ((slot / 3 * size + y) * 3 + slot % 3) * size;
            std::copy_n(pixels.data() + y * size * 4, size * 4, sheet.data() + to * 4);
        }
    };
    show(0, red);
    show(1, still);
    show(2, moved);
    // Exercise the exact sandbox / desktop motion adapter with the same
    // immutable dressed dog and a persistent engine, at three headings.
    std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(94), sc_destroy);
    c.check(bool(engine), "living actor");
    sc_use_model(engine.get(), green->motion());
    SCLivingActor actor{};
    actor.visible = actor.driven = 1;
    actor.species = green->movement();
    actor.clip = SCRun;
    actor.move = SCLiveRun;
    actor.event = SCLiveZoomies;
    actor.opacity = actor.side = 1;
    actor.velocity.x = 220;
    actor.size = 172;
    actor.anchor = actor.ground = {160, 242};
    const auto warm = c.studio.cacheUsage();
    for (int i = 0; i < 3; ++i) {
        actor.phase = actor.eventPhase = .15 + i * .25;
        actor.yaw = (i - 1) * .72;
        sc_living_act(engine.get(), sc_defaults(), &actor, 10. + i * .15);
        sc_portrait(engine.get(), &p);
        c.check(p.boneCount == 48 && p.expressionClip == actor.clip &&
                    std::abs(p.expressionPhase - actor.phase) < 1.e-6,
                "living actor animation clock");
        auto frame = render(*green);
        c.check(ThumbnailDifference(still, frame, size).distinct > 350,
                "living motion reaches renderer");
        show(3 + i, frame);
    }
    c.check(c.studio.cacheUsage().builds == warm.builds, "living actor rebuilds a fitted kit");
    c.save(L"Living-Accessories", sheet, size * 3, size * 2);
    std::printf("PASS enamel hit %d dyed pixels, %d moving accessory pixels, %d jaw changes\n",
                recolored, swing.distinct, jawChanges);
}

inline void photos(Camera &c) {
    c.subject = "photographs";
    photo::Lens lens;
    photo::Shot shot;
    shot.scene = photo::Sticker;
    shot.size = 1;
    shot.choose(9); // High five, including the wrist sparks.
    const auto base = c.pet(L"Clover");
    CreatorDesign art;
    art.detail.earL = 1;
    art.detail.earR = 4;
    art.detail.lengthL = 100;
    art.detail.lengthR = 79;
    art.detail.earTufts = 100;
    art.detail.hair = 2;
    art.detail.hairColor = 0x986ace;
    art.detail.bounce = 85;
    art.parts.push_back({SCWearBackpack, SCWearBase, 0x2d7f78});
    art.detail.decals = {{SCWearBackpack, 1, 0, 0, 124, 0xffb444}};
    const auto cat = c.apply(base, art);
    constexpr int side = 576, thumb = 288, cols = 4;
    Pixels sheet(cols * 2 * thumb * thumb * 4);
    for (int i = 0; i < 8; ++i) {
        shot.degrees = i * 45.;
        const auto image = lens.preview(c.studio, *cat, shot);
        c.check(image && image->size == Size{side, side}, "sticker render");
        const auto rgba = c.read(*image);
        int ink = 0, clear = side;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                if (!rgba[(y * side + x) * 4 + 3])
                    continue;
                ++ink;
                clear = std::min({clear, x, y, side - 1 - x, side - 1 - y});
            }
        c.check(ink > 9000 && clear >= 5, "cutout and overlay preserved");
        for (int y = 0; y < thumb; ++y)
            for (int x = 0; x < thumb; ++x) {
                const int dest = 4 * (((i / cols) * thumb + y) * cols * thumb + (i % cols) * thumb + x);
                const int src = 4 * (y * 2 * side + x * 2);
                for (int k = 0; k < 4; ++k)
                    sheet[dest + k] =
                        uint8_t((int(rgba[src + k]) + rgba[src + 4 + k] + rgba[src + side * 4 + k] +
                                 rgba[src + side * 4 + 4 + k] + 2) /
                                4);
            }
    }
    c.save(L"Living-Photo", sheet, thumb * cols, 2 * thumb);
    const auto badge = photo::badge(c.studio, *cat, SCTrickHighFive);
    c.check(badge && std::max(badge->size.wide, badge->size.high) == 112, "custom trick badge");
    const auto head = c.studio.face(*cat, .58);
    int w = 0, h = 0;
    const auto decoded = decode({head.data(), head.size()}, w, h);
    c.check(!decoded.empty() && w == 144 && h == 144, "catalog portrait");
    c.save(L"Living-Head", decoded, w, h);
}
} // namespace win::living_render

namespace win {
inline void livingRenderChecks(Studio &studio, const wstring &folder = L"") {
    living_render::Camera camera(studio, folder);
    living_render::reuse(camera);
    living_render::expressions(camera);
    living_render::headwear(camera);
    living_render::accessories(camera);
    living_render::photos(camera);
    living_render::catalog(camera);
    std::printf("PASS Living rendering: %d checks, %d direct draws, 109 bodies, 14 families, "
                "8 photo rotations, minimum margin %d px\n",
                camera.checks, camera.draws, camera.clearance);
}
} // namespace win
