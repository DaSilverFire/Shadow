#pragma once
// Included by Drawing.cpp. Project the two fitted tools with exactly the
// practice pad camera and the Direct3D head weights. No graphics device or
// screen access. Also cover round/narrow faces and scale changes.
struct DrawingBounds {
    int subjects = 0, poses = 0, grips = 0;
    double tight = 1e6, desktop = 1e6;
    std::string closest;
    // The compact pad, the shortest window, the widest one, and a wide
    // strip where width (rather than height) limits the pet's size.
    static constexpr Box surfaces[]{
        {18, 154, 342, 241}, {28, 119, 356, 295}, {104, 119, 594, 481}, {28, 119, 594, 295}};

    void inspect(const Cat &cat, const wstring &who) {
        label = narrow(who);
        ++subjects;
        const auto mesh = sc_model_mesh(cat.model);
        const auto finish = cat.finish.appearance(cat.family);
        vector<SCVertex> styled;
        const auto *rest = finish.bodyFit(cat.name).apply(cat.model, mesh, styled);
        check(rest != nullptr, "fit coat and body");
        DrawingPad pad;
        for (int tool : {SCArtBrush, SCArtPencil}) {
            SCMemeMesh kit{};
            std::unique_ptr<SCArtKit, decltype(&sc_art_free)> life(
                sc_art_make(cat.model, tool, rest, mesh.vertexCount, &kit),
                sc_art_free);
            check(life && kit.vertexCount && kit.indexCount, "fit drawing tool");
            ++grips;
            for (int j = 0; j < kit.vertexCount; ++j)
                check(kit.vertices[j].weights[0] == 255 && kit.vertices[j].bones[0] == 5,
                      "rigid head grip");
            for (pad.facing = 0; pad.facing < int(DrawingPad::angles.size()); ++pad.facing) {
                for (int i = 0; i < 48; ++i) {
                    // Projection is linear in side, so one solved skeleton
                    // suffices for all paper sizes and face widths.
                    pad.paper = surfaces[0];
                    const auto placement = pad.placement(cat);
                    const auto side = DrawingPad::lens(pad.paper).w;
                    SCPortrait p{};
                    sc_model_portrait(cat.motion(), SCIdle, double(i) / 48, placement.yaw,
                                      placement.size, &p);
                    sc_shape_head(cat.model, finish.proportions[BodyShape::Head],
                                  finish.proportions[BodyShape::Ears], &p);
                    const double cx = std::cos(p.yaw), sx = std::sin(p.yaw);
                    const double ce = std::cos(p.elevation), se = std::sin(p.elevation);
                    const double unit = p.span / side, tile = unit * 4.76;
                    const auto *s = p.skin[5];
                    double h[4], v[4];
                    for (int j = 0; j < 4; ++j) {
                        h[j] = (s[j] * cx - s[j + 4] * sx) * unit;
                        v[j] = -((s[j] * sx + s[j + 4] * cx) * se + s[j + 8] * ce) * unit;
                    }
                    ++poses;
                    for (double width : {1., .908, 1.105}) {
                        double l = 1., t = 1., r = -1., d = -1.;
                        for (int j = 0; j < kit.vertexCount; ++j) {
                            const auto *q = kit.vertices[j].position;
                            const double x = q[0] * width * h[0] + q[1] * h[1] + q[2] * h[2] + h[3];
                            const double y = q[0] * width * v[0] + q[1] * v[1] + q[2] * v[2] + v[3];
                            l = std::min(l, x);
                            r = std::max(r, x);
                            t = std::min(t, y);
                            d = std::max(d, y);
                        }
                        const double gap =
                            std::min({.64 * tile + l, .64 * tile - r, .88 * tile + t, .42 * tile - d});
                        desktop = std::min(desktop, gap / tile);
                        for (auto surface : surfaces) {
                            pad.paper = surface;
                            const auto view = pad.placement(cat);
                            const auto scale = DrawingPad::lens(surface).w;
                            const auto root = view.root;
                            const double free = std::min(
                                {root.x - surface.x + l * scale, surface.right() - root.x - r * scale,
                                 root.y - surface.y + t * scale, surface.bottom() - root.y - d * scale});
                            // Allow even the largest outline plus a full
                            // pixel of rounding at 100% display scale.
                            const double margin = free - 4.2 / 384 * tile * scale - 1.;
                            if (margin < tight) {
                                tight = margin;
                                closest = label + " tool " + std::to_string(tool) + " yaw " +
                                          std::to_string(view.yaw) + " frame " + std::to_string(i) +
                                          " width " + std::to_string(width) + " pad " +
                                          std::to_string(int(surface.w));
                            }
                        }
                    }
                }
            }
        }
    }
    void run(int adjustment = 0) {
        std::printf("Build and head adjustment %+d\n", adjustment);
        const auto verify = [&](const CatRef &base, Finish f, const wstring &name) {
            // Maximum head with original ears uses the least camera allowance.
            f.proportions.amounts.fill(adjustment);
            f.proportions[BodyShape::Ears] = std::min(0, adjustment);
            inspect(*dressed(base, f), name);
        };
        for (const auto &file : CatFile::all()) {
            const auto base = file.open();
            check(bool(base), "open pet");
            verify(base, {}, file.name);
            for (const auto &d : PetDesign::all()) {
                if (d.base != file.name)
                    continue;
                Finish f;
                f.selectLook(&d);
                verify(base, f, d.title);
            }
        }
        check(subjects == 138, "all bodies and alternate shapes");
        std::printf("PASS %d bodies and alternate shapes, %d grips, %d poses\n", subjects, grips, poses);
        for (const auto &outfit : costumes) {
            const auto files = CatFile::kind(outfit.family);
            check(!files.empty(), "outfit family");
            Finish f;
            f.wearMeme(&outfit);
            verify(files.front()->open(), f, outfit.title);
        }
        const auto views = poses * 3 * int(std::size(surfaces));
        std::printf(
            "Closest %s | %.3f logical px after outline and rounding, desktop gap %.5f of tile\n",
            closest.c_str(), tight, desktop);
        check(tight > 2 && desktop > .02, "complete grip within pad and desktop");
        check(subjects == 192 && grips == 384 && poses == 129024 && views == 1548288,
              "full camera sweep");
        std::printf(
            "PASS %d subjects, %d poses, %d camera cases, 7 angles, 48 phases, 3 face widths, 4 pads\n",
            subjects, poses, views);
    }
};
