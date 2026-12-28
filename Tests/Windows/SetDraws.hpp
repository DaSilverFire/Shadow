#pragma once

// Switching from a complete set to just its backpack should use the
// same upper allowance as the Mac editor, even without a head piece.
void backFraming() {
    int checked = 0;
    for (auto family : families) {
        const auto base = CatFile::named(speciesInfo(family).favorite)->open();
        for (const auto &style : costumes) {
            if (style.family != family || !sc_set_piece_name(style.kind, SCSetBack)) continue;
            Finish layer;
            check(layer.equip(SCSetBack, &style), "back accessory");
            const auto back = dressed(base, layer);
            layer.hat = Hat::crown;
            const auto raised = dressed(base, layer);
            for (const auto clip : {SCIdle, SCWalk, SCRun, SCSleep})
                for (const double yaw : {-.475, pi / 2, -pi / 2, 1.25 * pi}) {
                    Framing frame, reference;
                    frame.look(*base, clip, yaw);
                    const auto original = frame;
                    frame.look(*back, clip, yaw);
                    reference.look(*raised, clip, yaw);
                    check(frame.tall && frame.middle.x == reference.middle.x && frame.middle.y == reference.middle.y &&
                              frame.scale == reference.scale, "back-only camera must reserve the set height");
                    frame.look(*base, clip, yaw);
                    check(frame.tall == original.tall && frame.middle.y == original.middle.y && frame.scale == original.scale,
                          "removing back piece restores ordinary framing");
                    ++checked;
                }
        }
    }
    check(checked == 96, "six back accessories in four poses at four angles");
    std::printf("PASS %d back-only framing and removal checks\n", checked);
}

// Compare both storage forms with the real D3D buffers. Render every loose
// accessory without the body and without relying on a pre-rendered picture.
void setDraws(Renderer &renderer, const wchar_t *path) {
    backFraming();
    constexpr int width = 480;
    auto &studio = *renderer.studio;
    auto canvas = studio.canvas({width, width});
    check(bool(canvas), "piece canvas");
    Pixels data(size_t(width * width) * 4);
    Sheet gallery((64 + across - 1) / across);
    int drawn = 0, poses = 0, single = 0;
    for (const auto &set : costumes) {
        label = narrow(set.key);
        const auto base = CatFile::named(speciesInfo(set.family).favorite)->open();
        Finish legacy, parts;
        legacy.wearMeme(&set);
        legacy.ownMemeCoat = true;
        for (int i = SCSetHead; i <= SCSetNeck; ++i) {
            if (!sc_set_piece_name(set.kind, i)) continue;
            check(parts.equip(i, &set), "assemble set");
            Finish one;
            one.equip(i, &set);
            one.ownMemeCoat = true;
            ++single;
            if (i > SCSetBack) continue;
            const auto piece = dressed(base, one);
            int margin = 0, left = 0, top = 0, wide = 0, high = 0;
            for (double zoom : {1.5, 1.05, .70}) {
                check(studio.piece(*piece, i, *canvas, zoom), "draw accessory");
                check(studio.read(*canvas, canvas->size, data.data(), width * 4), "read accessory");
                int x0 = width, y0 = width, x1 = -1, y1 = -1;
                for (int y = 0; y < width; ++y)
                    for (int x = 0; x < width; ++x)
                        if (data[(y * width + x) * 4 + 3] > 16) {
                            x0 = std::min(x0, x); x1 = std::max(x1, x);
                            y0 = std::min(y0, y); y1 = std::max(y1, y);
                        }
                left = x0; top = y0; wide = x1 - x0 + 1; high = y1 - y0 + 1;
                margin = std::min({x0, y0, width - 1 - x1, width - 1 - y1});
                if (margin >= 9 && wide > 8 && high > 8)
                    break;
            }
            check(margin >= 9 && wide > 8 && high > 8, "piece missing or cropped");
            check(drawn < 64, "unexpected extra accessory");
            if (path) {
                Pixels tile(size_t(side * side) * 4);
                const double scale = double(std::max(wide, high)) / (side - 36);
                for (int y = 0; y < side; ++y)
                    for (int x = 0; x < side; ++x) {
                        const int u = int(left + wide * .5 + (x - side * .5) * scale);
                        const int v = int(top + high * .5 + (y - side * .5) * scale);
                        if (u >= 0 && u < width && v >= 0 && v < width)
                            std::copy_n(data.data() + (v * width + u) * 4, 4, tile.data() + (y * side + x) * 4);
                    }
                gallery.put(tile, drawn % across, drawn / across);
            }
            std::printf("Piece %d %s %s %dx%d margin %d\n", drawn, label.c_str(), pieceSlots[i].key, wide, high, margin);
            ++drawn;
        }
        parts.ownMemeCoat = true;
        check(!parts.meme && parts.setAction() == set.kind && legacy.wearing() == parts.pieces, "equivalent selection");
        const auto a = dressed(base, legacy), b = dressed(base, parts);
        for (double yaw : {set.heading, -pi / 2, pi / 2}) {
            SCPortrait p{};
            sc_model_flourish(base->motion(), set.kind, set.moment, -1, .06, yaw, 108, &p);
            const auto before = renderer.draw(*a, p);
            const auto now = renderer.draw(*b, p);
            check(ThumbnailDifference(before, now, side).matches(), "assembled and original full looks differ");
            ++poses;
        }
    }
    check(drawn == 64 && single == 130 && poses == 162, "incomplete piece coverage");
    gallery.save(path);
    std::printf("PASS %d pieces, %d isolated accessories and %d complete set renders in both storage forms\n", single, drawn, poses);
}
