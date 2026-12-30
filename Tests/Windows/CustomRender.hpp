#pragma once
// Direct3D checks on transparent private textures. Render with the real
// editor camera, leaving an overscan border to detect clipped geometry.
struct CustomImages {
    static constexpr int side = 224, guard = 24, tile = side + guard * 2;
    static constexpr int columns = 4, rows = 8;
    Studio &studio;
    const fs::path &out;
    bool warp;
    std::shared_ptr<Studio::Canvas> canvas = studio.canvas({tile, tile});
    int subjects = 0, frames = 0, board = 0, row = 0, clearance = side;
    Bytes sheet;
    static int difference(const Bytes &a, const Bytes &b) {
        int n = 0;
        for (size_t j = 0; j < a.size(); j += 4) {
            const int change = std::abs(int(a[j]) - b[j]) + std::abs(int(a[j + 1]) - b[j + 1]) +
                               std::abs(int(a[j + 2]) - b[j + 2]);
            if (change >= 32)
                ++n;
        }
        return n;
    }
    static SCPortrait portrait(const Cat &cat, double yaw, bool pads, Framing &framing) {
        framing.look(cat, SCIdle, yaw);
        SCPortrait pose{};
        if (pads)
            sc_model_beans(cat.motion(), 1, yaw, side * framing.scale, &pose);
        else
            sc_model_portrait(cat.motion(), SCIdle, .085, yaw, side * framing.scale, &pose);
        return pose;
    }
    Bytes pose(const Cat &cat, double yaw, bool pads = false) {
        Framing framing;
        const auto pose = portrait(cat, yaw, pads, framing);
        const auto saved = pose;
        studio.clear(*canvas);
        expect(studio.draw(cat, pose, *canvas, guard + framing.middle.x * side,
                           guard + framing.middle.y * side, !cat.paleLine),
               "render custom pet");
        expect(!std::memcmp(&pose, &saved, sizeof(pose)), "shared pose unchanged");
        ++frames;
        auto data = pixels(studio, *canvas);
        int n = 0, clear = tile;
        for (int y = 0; y < tile; ++y)
            for (int x = 0; x < tile; ++x)
                if (data[(y * tile + x) * 4 + 3] > 160) {
                    ++n;
                    clear = std::min({clear, x, y, tile - x - 1, tile - y - 1});
                }
        clear -= guard;
        clearance = std::min(clearance, clear);
        if (clear < 0)
            std::printf("Outside tile %s yaw %.2f paw %d gap %d\n", scope.c_str(), yaw, pads, clear);
        expect(n > 430, "pet has a visible silhouette");
        return data;
    }
    // Compare the exact drawing inputs independently of GPU sample rounding.
    // These six material controls have no accessories or imported geometry.
    static Bytes inputs(const Cat &cat, bool pads) {
        Framing framing;
        auto p = portrait(cat, 0, pads, framing);
        const auto mesh = sc_model_mesh(cat.model);
        const auto fit = cat.finish.appearance(cat.family).bodyFit(cat.name);
        vector<SCVertex> copy;
        const auto *rest = fit.apply(cat.model, mesh, copy);
        expect(rest && p.boneCount == 48, "restoration mesh and pose");
        Bytes data;
        const auto append = [&](const void *ptr, size_t bytes) {
            const auto *first = static_cast<const uint8_t *>(ptr);
            data.insert(data.end(), first, first + bytes);
        };
        append(rest, sizeof(SCVertex) * mesh.vertexCount);
        append(mesh.indices, sizeof(uint32_t) * mesh.indexCount);
        if (cat.dog) {
            SCMuzzleMesh head{};
            std::unique_ptr<SCMuzzle, decltype(&sc_muzzle_free)> muzzle(
                sc_muzzle_make(cat.model, rest, mesh.vertexCount, &head), sc_muzzle_free);
            expect(muzzle && head.headCount, "restoration muzzle");
            append(head.vertices, sizeof(SCVertex) * head.vertexCount);
            append(head.indices, sizeof(uint32_t) * (head.headCount + head.mouthCount));
            sc_muzzle_pose(head.fit, &p);
        }
        const auto &shape = cat.finish.proportions;
        if (shape[BodyShape::Head] || shape[BodyShape::Ears])
            sc_shape_head(cat.model, shape[BodyShape::Head], shape[BodyShape::Ears], &p);
        append(&p, sizeof p);
        append(&framing.middle.x, sizeof framing.middle.x);
        append(&framing.middle.y, sizeof framing.middle.y);
        append(&cat.paleLine, sizeof cat.paleLine);
        return data;
    }
    struct Sample {
        Finish finish;
        Bytes geometry, median;
        bool varied;
    };
    Sample sample(const Cat &cat, bool pads) {
        Sample s{cat.finish, inputs(cat, pads), {}, false};
        CoatDraws frames;
        for (auto &frame : frames)
            frame = pose(cat, 0, pads);
        for (size_t i = 1; i < frames.size(); ++i)
            s.varied |= frames[i] != frames.front();
        expect(!warp || !s.varied, "WARP varied on identical input");
        s.median = steadyCoat(frames, tile);
        expect(!s.median.empty(), "coverage or colour unstable on identical input");
        return s;
    }
    void restored(const Sample &before, const Cat &cat, bool pads, const char *label) {
        const auto after = sample(cat, pads);
        expect(before.finish == after.finish && before.geometry == after.geometry,
               "restored material, vertices, joints, shadows and camera must match exactly");
        // WARP and repeatable hardware must be byte-exact. On hardware that
        // varies on identical input, use the same bounded comparison as PetFiles.
        const bool exact = warp || (!before.varied && !after.varied);
        const ThumbnailDifference delta(before.median, after.median, tile);
        std::printf("%s %s: exact inputs, alpha %d, peak %d, total %d, over one %d, %s\n",
                    scope.c_str(), label, delta.alpha, delta.peak, delta.total, delta.aboveOne,
                    exact ? "strict" : "hardware median");
        expect(delta.matches(exact), label);
    }
    void flush() {
        if (!row)
            return;
        const auto path = out / (L"Fittings-" + std::to_wstring(++board) + L".png");
        expect(!fs::exists(path) && encode(path.wstring(), sheet.data(), tile * columns, tile * row),
               "save offscreen sheet");
        sheet.clear();
        row = 0;
    }
    void inspect(const Cat &cat, const wstring &name) {
        scope = narrow(name);
        const double angles[columns]{-.86, .0, 1.14, 0};
        sheet.resize(size_t(row + 1) * tile * tile * columns * 4);
        Bytes whole;
        for (int i = 0; i < columns; ++i) {
            const auto frame = pose(cat, angles[i], i == 3);
            if (i == 1)
                whole = frame;
            if (i == 3)
                expect(difference(whole, frame) > 120, "distinct paw pose");
            for (int y = 0; y < tile; ++y) {
                const auto base = (size_t(row * tile + y) * columns + i) * tile * 4;
                std::copy_n(frame.data() + y * tile * 4, tile * 4, sheet.data() + base);
            }
        }
        std::printf("Sheet %d row %d %s\n", board + 1, row + 1, scope.c_str());
        ++subjects;
        if (++row == rows)
            flush();
    }
    void dyes(const CatRef &base) {
        scope = narrow(base->name);
        const auto original = sample(*base, false);
        Finish f;
        f.coat = 0x5dcace;
        const auto dyed = pose(*dressed(base, f), 0);
        expect(difference(dyed, original.median) > 140, "base coat visible");
        f.regions[FurColors::Nose] = 0xf84b80;
        const auto nose = pose(*dressed(base, f), 0);
        f.regions[FurColors::Nose] = 0x2f1a57;
        const int delta = difference(nose, pose(*dressed(base, f), 0));
        std::printf("Nose %s %d changed pixels at rest\n", scope.c_str(), delta);
        expect(delta > 2, "nose visible at rest");
        f.regions[FurColors::Head] = 0x8956da;
        expect(difference(dyed, pose(*dressed(base, f), 0)) > 120, "head color on its own");
        const auto feet = pose(*dressed(base, f), 0, true);
        f.beans = 0xa6f847;
        const auto beans = sample(*dressed(base, f), true);
        const int pads = difference(feet, beans.median);
        std::printf("Toe beans %s %d changed pixels with paw raised\n", scope.c_str(), pads);
        expect(pads > 3, "toe bean color visible");
        f.proportions[BodyShape::Head] = 100;
        const auto changed = dressed(base, f);
        expect(inputs(*changed, true) != beans.geometry, "head adjustment changes drawing inputs");
        expect(difference(beans.median, pose(*changed, 0, true)) > 140, "head shape visible");
        f.proportions[BodyShape::Head] = 0;
        restored(beans, *dressed(base, f), true, "reversible shape");
        restored(original, *base, false, "original remains unchanged");
    }
};

void wildRenders(Studio &studio, const fs::path &creator, const fs::path &out) {
    CustomImages images{studio, out, false};
    expect(bool(images.canvas), "Direct3D grooming target");
    for (const auto *name : {L"Sprout", L"Campfire", L"Orbit"}) {
        const auto path = creator / L"WildStudio" / (wstring(name) + L".shadowpet");
        const auto draft = exchange::read(path.wstring(), SCSpeciesCat);
        expect(draft.pet && draft.pet->motion() && !draft.pet->finish.groom.empty(), "groomed example");
        images.inspect(*draft.pet, name);
    }
    images.flush();
    int count = 0, originals = 0;
    for (const auto *name : {L"Shadow", L"Biscuit", L"Sola", L"Lumi", L"Leo", L"Noodle", L"Hazel", L"Wisp"}) {
        const auto base = CatFile::named(name)->open();
        expect(bool(base), "brush-tail sample");
        Finish brush;
        brush.groom.fluff = 100;
        brush.tail = Finish::Brush;
        const auto groomed = dressed(base, brush);
        images.inspect(*groomed, wstring(name) + L" brush");
    }
    images.flush();
    std::set<int> families;
    for (const auto &file : CatFile::all()) {
        const auto base = file.open();
        expect(bool(base), "ordinary pet available");
        const bool big = file.name == L"Sola" || file.name == L"Lumi" || file.name == L"Leo";
        if (big) {
            expect(base->family == SCSpeciesCat && base->movement() == SCSpeciesCat,
                   "new cat movement");
            images.inspect(*base, file.name);
            ++originals;
        }
        Finish f;
        f.groom = {1 + count % 4, 1 + (count / 4) % 4, 1 + count % 6, 100, 0x713356};
        f.proportions.amounts.fill(100);
        const auto pet = dressed(base, f);
        expect(pet && pet->motion() == base->motion() && pet->movement() == base->movement(),
               "grooming preserves the movement guide");
        images.inspect(*pet, file.name + L" groomed");
        families.insert(base->family);
        auto normal = dressed(pet, {});
        expect(normal && normal->motion() == base->motion() && normal->finish == Finish{},
               "return to original actor");
        ++count;
    }
    images.flush();
    expect(originals == 3 && count == 118 && families.size() == 14, "all template species");
    std::printf("Minimum groomed or new cat clearance at 224 px: %d px\n", images.clearance);
    expect(images.clearance >= 0, "groomed or new pet clipped in idle or paw view");
    std::printf("PASS %d Direct3D frames, %d groomed templates, three wild cats, three recipes, 14 rigs\n",
                images.frames, count);
}

void renders(Studio &studio, const fs::path &creator, const fs::path &out, bool warp) {
    CustomImages images{studio, out, warp};
    expect(bool(images.canvas), "Direct3D target");
    for (auto name : samples) {
        const auto draft = exchange::read(recipe(creator, name).wstring(), SCSpeciesCat);
        images.inspect(*draft.pet, name);
    }
    images.flush();
    for (auto name : {L"Shadow", L"Luna", L"Ash", L"Biscuit", L"Frankie", L"Clover"}) {
        auto file = CatFile::named(name);
        expect(file && file->name == name, "representative template");
        images.dyes(file->open());
    }
    for (const auto &file : CatFile::all()) {
        const auto cat = file.open();
        expect(bool(cat), "available built-in model");
        const auto check = [&](Finish f, const wstring &name) {
            f.proportions.amounts.fill(100);
            f.coat = 0x9a6145;
            f.regions[FurColors::Muzzle] = 0xffdbac;
            f.regions[FurColors::Chest] = 0xffe8cb;
            f.regions[FurColors::FrontPaws] = 0xffdcb5;
            f.regions[FurColors::Nose] = 0x542641;
            f.beans = 0xfa96ac;
            images.inspect(*dressed(cat, f), name);
        };
        check({}, file.name);
        for (const auto &design : PetDesign::all())
            if (design.base == file.name) {
                Finish f;
                f.selectLook(&design);
                check(f, design.title);
            }
    }
    images.flush();
    std::printf("Minimum clearance at 224 px: %d px\n", images.clearance);
    expect(images.clearance >= 0, "full silhouette inside idle and paw editor tiles");
    expect(images.subjects == 154, "118 templates, 32 designs, 4 recipes");
    std::printf("PASS %d Direct3D frames of %d fits and material controls\n", images.frames,
                images.subjects);
}
