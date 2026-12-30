#pragma once
// Included by CreatorTools.cpp. The test observes actual D3D output, not
// just barycentric coordinates in isolation. The comparison pet shares the
// identical motion and fitted body, down to its shader-only adjustments.
struct Probe {
    int triangle = -1;
    double error = 0;
    int hits = 0, pixels = 0;
};
Probe contactProbe(Studio &studio, Studio::Canvas &canvas, const CatRef &body, Finish &finish, double yaw) {
    auto cat = dressed(body, finish);
    SCPortrait p{};
    constexpr int side = 360;
    sc_model_portrait(cat->motion(), SCIdle, .085, yaw, 239., &p);
    const auto root = Spot{180, 264};
    Studio::Contact face{}, hit{};
    expect(studio.contact(*cat, p, false, face), "project facial handles");
    expect(studio.contact(*cat, p, true, hit) && hit.topology && hit.surface, "paint surface");
    const auto front = face.points;
    const double cx = .5 * (front.eyes[0].x + front.eyes[1].x);
    const double cy = .5 * (front.eyes[0].y + front.eyes[1].y);
    Probe result;
    BrushMark brush;
    brush.radius = .121;
    brush.softness = .04;
    brush.color = 0x1ffd83;
    double px = 0, py = 0;
    for (double z : {-.22, -.31, -.12}) {
        for (double x : {-.12, .12, -.26, .26, 0.}) {
            const double atX = cx + x * p.span, atY = cy + z * p.span;
            SCPaintHit h{};
            if (!sc_paint_pick(hit.surface, &hit.pose, atX, atY, &h)) continue;
            expect(sc_paint_accepts(hit.surface, h), "contact is eligible");
            SCPoint landed{};
            expect(sc_paint_project(hit.surface, &hit.pose, h, &landed), "project clicked point");
            result.error = std::max(result.error, std::hypot(landed.x - atX, landed.y - atY));
            ++result.hits;
            if (result.triangle >= 0) continue;
            brush.move(h);
            result.triangle = h.triangle;
            px = atX + root.x;
            py = atY + root.y;
        }
    }
    expect(result.hits && result.error < .01, "pick projects back to the same point");
    SCPaintHit miss{};
    expect(!sc_paint_pick(hit.surface, &hit.pose, -10000, -10000, &miss), "no background paint");
    auto d = finish.creator.get();
    d.topology = hit.topology;
    d.dabs = {brush};
    const auto painted = CreatorRef(d);
    const auto draw = [&](const Cat &who) {
        studio.clear(canvas);
        expect(studio.draw(who, p, canvas, root.x, root.y, false), "paint render");
        return pixels(studio, canvas);
    };
    const auto first = draw(*cat);
    finish.creator = painted;
    auto after = dressed(body, finish);
    const auto second = draw(*after);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const int i = 4 * (y * side + x);
            if (std::hypot(x + .5 - px, y + .5 - py) > 6.) continue;
            const int delta = std::max({std::abs(first[i + 1] - second[i + 1]),
                                        std::abs(first[i + 2] - second[i + 2]), std::abs(first[i] - second[i])});
            if (delta >= 35 && second[i + 3] > 220) ++result.pixels;
        }
    std::printf("CONTACT %s triangle=%d hits=%d error=%.7f ink=%d\n", narrow(body->name).c_str(),
                result.triangle, result.hits, result.error, result.pixels);
    expect(result.pixels > 5, "visible pigment around the physical cursor");
    d.dabs.front().mirror = true;
    d.dabs.front().layer = 1;
    d.dabs.front().color = 0xffd172;
    finish.creator = CreatorRef(std::move(d));
    return result;
}

void surfaces(Studio &studio, const fs::path &out) {
    const auto canvas = studio.canvas({360, 360});
    const auto paper = studio.canvas({452, 236});
    constexpr int side = 152;
    const auto card = studio.canvas({side, side});
    expect(bool(canvas) && bool(card) && bool(paper), "surface targets");
    const int clips[] = {SCIdle, SCWalk, SCRun, SCIdle, SCMeow, SCLeft, SCPurr, SCSleep};
    const double yaws[] = {0., -1.51, 1.52, 3.14, -.28, .53, -.62, -.33};
    constexpr int cols = int(std::size(clips));
    constexpr int width = side * cols;
    const double phases[] = {.085, .27, .53, .24, .46, .4, .42, .41};
    std::set<int> families;
    std::set<uint64_t> topologies;
    int count = 0, hits = 0, least = 9999, pictures = 0, edges = 0, tools = 0;
    double worst = 0;
    for (const auto &file : CatFile::all()) {
        scope = narrow(file.name);
        auto body = file.open();
        expect(body && !body->imported && body->family == file.family, "offline template");
        families.insert(body->family);
        auto f = Finish{};
        CreatorDesign d;
        // Include the older shader presets along with the new controls.
        const int sign = count % 2 ? -1 : 1;
        for (int i = 0; i < FacePlan::Count; ++i) d.face[i] = sign * (i % 3 ? 100 : -100);
        f.creator = CreatorRef(d);
        f.proportions[BodyShape::Head] = sign * 55;
        f.proportions[BodyShape::Ears] = -sign * 38;
        f.face = count % 3 == 0 ? Finish::Round : count % 3 == 1 ? Finish::Narrow : Finish::OwnFace;
        f.groom.fluff = count % 4 == 0 || file.name == L"Lumi" ? 90 : 18;
        const auto result = contactProbe(studio, *canvas, body, f, sign * .22);
        worst = std::max(worst, result.error);
        hits += result.hits;
        least = std::min(least, result.pixels);
        topologies.insert(f.creator->topology);
        d = f.creator.get();
        if (count % 3 == 0) d.parts.push_back(CreatorBook::newPart(SCWearHat, SCWearBase));
        if (count % 3 == 1 || body->dog) d.parts.push_back(CreatorBook::newPart(SCWearBackpack, SCWearBase));
        d.parts.push_back(CreatorBook::newPart(SCWearGlasses, SCWearBase));
        d.parts.push_back(CreatorBook::newPart(SCWearCollar, SCWearBase));
        d.parts.push_back(CreatorBook::newPart(SCWearCollar, SCWearStar));
        f.creator = CreatorRef(d);
        const auto cat = dressed(body, f);
        Bytes sheet(width * side * 4, 0);
        bool nearEdge = false;
        for (int i = 0; i < cols; ++i) {
            Framing frame;
            frame.look(*cat, clips[i], yaws[i]);
            SCPortrait p{};
            sc_model_portrait(cat->motion(), clips[i], phases[i], yaws[i], side * frame.scale, &p);
            if (i == 5) sc_model_beans(cat->motion(), 1., yaws[i], side * frame.scale, &p);
            p.poolCount = 0;
            p.markCount = 0;
            studio.clear(*card);
            expect(studio.draw(*cat, p, *card, frame.middle.x * side, frame.middle.y * side, false), "pose with kit");
            const auto raw = pixels(studio, *card);
            int visible = 0;
            for (int y = 0; y < side; ++y)
                for (int x = 0; x < side; ++x) {
                    const int a = (y * side + x) * 4, b = (y * width + i * side + x) * 4;
                    if (raw[a + 3] >= 160) {
                        ++visible;
                        if (!x || !y || x == side - 1 || y == side - 1) nearEdge = true;
                    }
                    for (int c = 0; c < 3; ++c) {
                        const int bg = c == 2 ? 255 : c == 1 ? 234 : 203;
                        sheet[b + c] = uint8_t(std::min(255, int(raw[a + c]) + (255 - raw[a + 3]) * bg / 255));
                    }
                    sheet[b + 3] = 255;
                }
            expect(visible > 400, "visible pet at thumbnail size");
            ++pictures;
        }
        if (nearEdge) { ++edges; std::printf("EDGE %s\n", scope.c_str()); }
        // The brush and pencil only appear in the drawing pad here. Use
        // its actual camera and check the entire paper, including the
        // clearance beyond the pet's portrait reserved for the handle.
        DrawingPad pad;
        pad.paper = {0, 0, 452, 236};
        for (int facing = 0; facing < int(DrawingPad::angles.size()); ++facing) {
            pad.facing = facing;
            const auto place = pad.placement(*cat);
            SCPortrait pose{};
            sc_model_portrait(cat->motion(), SCIdle, .085, place.yaw, place.size, &pose);
            pose.poolCount = 0;
            for (int tool : {SCArtBrush, SCArtPencil}) {
                studio.clear(*paper);
                expect(studio.draw(*cat, pose, *paper, place.root.x, place.root.y, false, true, nullptr, true, tool),
                       "wearables with drawing tools");
                const auto raw = pixels(studio, *paper);
                int material = 0, cut = 0;
                for (int y = 0; y < 236; ++y)
                    for (int x = 0; x < 452; ++x) {
                        if (raw[(y * 452 + x) * 4 + 3] < 160) continue;
                        ++material;
                        if (x == 0 || y == 0 || x == 451 || y == 235) ++cut;
                    }
                expect(material > 800, "drawing pose visible");
                if (cut) { ++edges; std::printf("PAD EDGE %s %d %d %d\n", scope.c_str(), facing, tool, cut); }
                ++tools;
            }
        }
        const auto png = encode(sheet.data(), width, side);
        exchange::saveBytes((out / (file.name + L".png")).wstring(), png.data(), png.size(), false);
        studio.releaseContact();
        ++count;
    }
    std::printf("RENDER %d pets %zu families %d poses, %d picks, max error %.7f px, minimum %d changed pixels, %d edge cases\n",
                count, families.size(), pictures, hits, worst, least, edges);
    std::printf("PAD %d real drawing tool poses, seven angles and two implements\n", tools);
    expect(count == 118 && families.size() == 14 && hits >= count && pictures == 944 && tools == 1652, "catalog coverage");
    expect(!edges, "no opaque pixels cut by the preview tile");
}
