#pragma once
// Exercise the full Windows shader and cached resources. Switching between
// editable features on the same body must not leave a stale iris or jaw.
Bytes stockFaceInputs(const CatRef &pet, int side) {
    Framing framing;
    framing.look(*pet, SCIdle, 0);
    SCPortrait pose{};
    sc_model_portrait(pet->motion(), SCIdle, .085, 0, side * framing.scale, &pose);
    pose.poolCount = pose.markCount = 0;
    const auto mesh = sc_model_mesh(pet->model);
    auto fit = pet->finish.appearance(pet->family).bodyFit(pet->name);
    vector<SCVertex> copy;
    const auto *rest = fit.apply(pet->model, mesh, copy);
    expect(rest && pose.boneCount == 48, "stock face geometry");
    Bytes data;
    const auto append = [&](const void *ptr, size_t length) {
        const auto *p = static_cast<const uint8_t *>(ptr);
        data.insert(data.end(), p, p + length);
    };
    append(rest, sizeof(SCVertex) * mesh.vertexCount);
    append(mesh.indices, sizeof(uint32_t) * mesh.indexCount);
    if (pet->dog) {
        SCMuzzleMesh m{};
        std::unique_ptr<SCMuzzle, decltype(&sc_muzzle_free)> jaw(
            sc_muzzle_make(pet->model, rest, mesh.vertexCount, &m), sc_muzzle_free);
        expect(jaw && m.headCount, "stock face muzzle");
        append(m.vertices, sizeof(SCVertex) * m.vertexCount);
        append(m.indices, sizeof(uint32_t) * (m.headCount + m.mouthCount));
        sc_muzzle_pose(m.fit, &pose);
    }
    append(&pose, sizeof pose);
    append(&framing.middle, sizeof framing.middle);
    append(&framing.scale, sizeof framing.scale);
    return data;
}

void faceRigs(Studio &s, const fs::path &out, bool warp) {
    constexpr int side = 234, columns = 7;
    auto target = s.canvas({side, side});
    expect(bool(target), "face canvas");
    std::set<int> families;
    int total = 0, included = 0, draws = 0, exact = 0, automatic = 0;
    int rawOutliers = 0, unsteady = 0, mismatches = 0, controls = 0;
    int repeats = 0, comparisons = 0, peakRepeat = 0, peakMedian = 0;
    for (const auto &file : CatFile::all()) {
        if (warp && file.name != L"Briar" && file.name != L"Shadow" && file.name != L"Biscuit" &&
            file.name != L"Cloud" && file.name != L"Noodle" && file.name != L"Sola" &&
            file.name != L"Comet") {
            ++total; // preserve the catalog index used to choose the mesh and face combination
            continue;
        }
        ++included;
        scope = narrow(file.name);
        const auto base = file.open();
        expect(base && !base->imported, "open catalog model");
        const bool first = families.insert(base->family).second;
        const auto view = [&](const CatRef &pet, int clip, double yaw, double phase, FrameSelection pinned = {}) {
            Framing frame;
            frame.look(*pet, clip, yaw);
            SCPortrait p{};
            sc_model_portrait(pet->motion(), clip, phase, yaw, side * frame.scale, &p);
            p.poolCount = p.markCount = 0;
            const auto pristine = p;
            s.clear(*target);
            expect(s.draw(*pet, p, *target, side * frame.middle.x, side * frame.middle.y, false, true,
                          nullptr, true, SCArtNone, pinned), "render face");
            expect(!std::memcmp(&p, &pristine, sizeof p), "drawing preserves the source pose");
            auto data = pixels(s, *target);
            int solid = 0;
            for (int i = 0; i < side * side; ++i) {
                if (data[4 * i + 3] < 160) continue;
                ++solid;
                if (i < side || i >= side * (side - 1) || !((i + 1) % side) || !(i % side))
                    expect(false, "clipped face preview");
            }
            expect(solid > 820, "visible portrait");
            ++draws;
            return data;
        };
        const auto front = [&](const CatRef &p) { return view(p, SCIdle, 0., .085); };
        const auto report = [&](const char *message, const ThumbnailDifference &d) {
            std::printf("DIFF %s %s: alpha %d peak %d total %d over-one %d distinct %d\n",
                        scope.c_str(), message, d.alpha, d.peak, d.total, d.aboveOne, d.distinct);
        };
        // Check each frame against the median of its seven-frame block, not
        // an arbitrary first draw that can itself be a hardware MSAA outlier.
        // Preserve the original first-vs-later measurement as a diagnostic.
        // WARP must be exact. All hardware subjects get three independent
        // seven-draw medians, with the same aggregation on both sides.
        int step = 0;
        const auto sample = [&](const CatRef &pet, FrameSelection pinned = {}) {
            constexpr int area = side * side, thumb = 128 * 128;
            const auto within = [&](const ThumbnailDifference &diff) {
                return !diff.alpha && diff.peak <= 64 && diff.total <= 128 * area / thumb &&
                       diff.distinct <= 2 * area / thumb && diff.aboveOne <= 10 * area / thumb &&
                       (!warp || !diff.total);
            };
            ++step;
            const auto before = stockFaceInputs(pet, side);
            const auto material = pet->finish;
            std::array<Bytes, 3> batches;
            for (auto &batch : batches) {
                CoatDraws group;
                for (auto &photo : group) photo = view(pet, SCIdle, 0., .085, pinned);
                expect(stockFaceInputs(pet, side) == before && pet->finish == material,
                       "exact CPU inputs across repeated batches");
                for (size_t i = 1; i < group.size(); ++i) {
                    const ThumbnailDifference raw(group[0], group[i], side);
                    if (!within(raw)) {
                        ++rawOutliers;
                        std::printf("First-reference sample %d index %zu ",step,i);
                        report("identical-input pair", raw);
                    }
                    expect(!raw.alpha && (!warp || !raw.total), "exact coverage and software bytes");
                }
                batch = steadyCoat(group, side, 10 * area / thumb);
                expect(!batch.empty(), "stable face coverage and colour");
                for (const auto &photo : group) {
                    const ThumbnailDifference diff(batch, photo, side);
                    peakRepeat = std::max(peakRepeat, diff.peak);
                    ++repeats;
                    if (!within(diff)) {
                        ++unsteady;
                        std::printf("Block sample %d ",step);
                        report("draw vs median", diff);
                    }
                }
                if (warp) return std::move(batch);
            }
            auto result = batches[0];
            for (size_t i = 0; i < result.size(); ++i) {
                const auto b = batches[1][i], c = batches[2][i];
                result[i] = std::clamp(result[i], std::min(b, c), std::max(b, c));
            }
            for (const auto &batch : batches) {
                const ThumbnailDifference diff(batch, result, side);
                if (!within(diff)) {
                    ++unsteady;
                    report("independent batch vs consensus", diff);
                }
            }
            return result;
        };
        const auto same = [&](const Bytes &a, const Bytes &b, const char *message) {
            const ThumbnailDifference diff(a, b, side);
            peakMedian = std::max(peakMedian, diff.peak);
            ++comparisons;
            if (file.name == L"Comet" || file.name == L"Sola" || !diff.matches(warp))
                report(message, diff);
            if (!diff.matches(warp)) ++mismatches;
            expect(!diff.alpha && (!warp || !diff.total), message);
        };
        Bytes grid(columns * side * side * 4, 0);
        const auto show = [&](int n, const Bytes &photo) {
            for (int y = 0; y < side; ++y)
                for (int x = 0; x < side; ++x) {
                    const int i = (y * side + x) * 4;
                    const int j = ((y * columns + n) * side + x) * 4;
                    for (int c = 0; c < 3; ++c) {
                        const int bg = c == 2 ? 255 : c == 1 ? 238 : 215;
                        grid[j + c] = uint8_t(std::min(255, int(photo[i + c]) + (255 - photo[i + 3]) * bg / 255));
                    }
                    grid[j + 3] = 255;
                }
        };
        const auto inputs = stockFaceInputs(base, side);
        const auto finish = base->finish;
        const auto original = sample(base);
        show(0, original);
        CreatorDesign d;
        auto &a = d.expressions;
        const auto build = [&] {
            expect(d.valid(), "valid face combination");
            auto f = Finish{};
            f.creator = CreatorRef(d);
            return dressed(base, f);
        };
        for (int c = 0; c < FaceArt::Count; ++c) {
            a.style[c] = -1;
            a.frames[c] = {FaceArt::starter(c, file.name == L"Shadow")};
        }
        const auto pen = build();
        const auto drawn = sample(pen);
        const bool control = !warp || file.name == L"Comet";
        if (control) ++controls;
        const auto inkInputs = control ? stockFaceInputs(pen, side) : Bytes{};
        if (control)
            same(drawn, sample(pen), "same drawn face before editing");
        expect(ThumbnailDifference(original, drawn, side).distinct > 100, "drawn face visible");
        show(1, drawn);
        auto copy = a.frames[0][0];
        copy.track = SCIdle;
        auto strokes = copy.lines();
        strokes[1].color = strokes[5].color = 0x38ced6;
        copy.replace(std::move(strokes));
        a.frames[0].push_back(copy);
        const auto customIdle = build();
        const auto overridden = sample(customIdle);
        expect(ThumbnailDifference(drawn, overridden, side).distinct > 10, "explicit action drawing visible");
        same(overridden, sample(customIdle, {0, 1}), "authored frame replaces automatic motion for this channel only");
        ++exact;
        a.frames[0].pop_back();
        const auto automaticCall = view(pen, SCMeow, 0, .47);
        const auto manualCall = view(pen, SCMeow, 0, .47, {2, 0});
        if (ThumbnailDifference(automaticCall, manualCall, side).distinct > 1) ++automatic;
        show(2, automaticCall);
        for (int c = 0; c < 3; ++c) a.style[c] = (total + c) % 3 + 1;
        const auto parts = build();
        const auto three = front(parts);
        expect(ThumbnailDifference(original, three, side).distinct > 100, "mesh features visible");
        show(3, three);
        show(4, view(parts, SCMeow, -.55, .415));
        d.face[total % FacePlan::Count] = total % 2 ? -71 : 71;
        a.style[total % 3] = -1;
        a.style[(total + 1) % 3] = 0;
        const auto mixed = build();
        show(5, view(mixed, SCWalk, .61, .18));
        show(6, view(mixed, SCSleep, -.25, .52));
        if (first) {
            // Explicit tint beats the pet color. Omitting it follows the pet's
            // original heterochromia and nose color on every movement family.
            d = {};
            a.style = {2, 1, 3};
            Finish f;
            f.creator = CreatorRef(d);
            f.eyes = 0x399db8;
            f.otherEye = 0xc26f12;
            f.regions[FurColors::Nose] = 0xe98473;
            const auto implicit = sample(dressed(base, f));
            a.tints = {0x399db8, 0xc26f12, 0xe98473, std::nullopt};
            f.creator = CreatorRef(d);
            same(implicit, sample(dressed(base, f)), "tint inheritance");
            a.tints[0] = 0x8e2c89;
            f.creator = CreatorRef(d);
            expect(ThumbnailDifference(implicit, front(dressed(base, f)), side).distinct > 4, "independent iris tint");
        }
        d = {};
        a.style[0] = 0;
        a.frames[0] = {FaceArt::starter(0, true)};
        same(original, sample(build()), "dormant frames do not draw");
        const auto restored = sample(pen);
        if (control) {
            expect(inkInputs == stockFaceInputs(pen, side), "unchanged ink mesh, camera and pose");
            const auto repeat = sample(pen);
            same(restored, repeat, "same drawn face after editing");
            same(drawn, repeat, "ink cache independent repeat");
        }
        same(drawn, restored, "ink cache after style changes");
        same(original, sample(base), "restore stock after changes");
        expect(inputs == stockFaceInputs(base, side) && finish == base->finish,
               "stock mesh, pose, camera and material restored exactly");
        const auto png = encode(grid.data(), columns * side, side);
        exchange::saveBytes((out / (file.name + L".png")).wstring(), png.data(), png.size(), false);
        ++total;
    }
    expect(total == 118 && (warp ? included == 7 : included == total && families.size() == 14) &&
           exact == included && automatic == included, "full face coverage");
    std::printf("STABILITY draws %d raw first-reference outliers %d, controls %d, block failures %d, comparison failures %d\n",
                draws, rawOutliers, controls, unsteady, mismatches);
    expect(!unsteady && !mismatches && (warp || controls == included), "independent stability controls");
    std::printf("PASS %d pets, %zu movement families, %d Direct3D draws, %d authored idle overrides, %d automatic call differences\n",
                included, families.size(), draws, exact, automatic);
    std::printf("PASS %d repeats (peak %d), %d median comparisons (peak %d), exact alpha and inputs, WARP required %d\n",
                repeats, peakRepeat, comparisons, peakMedian, int(warp));
}
