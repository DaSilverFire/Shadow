#pragma once
// Read the app's own D2D canvases. Exercise real WIC JPEG/PNG resources and
// fractional scale without touching the desktop, pointer or saved settings.
void roomArtChecks(Studio &studio, const wstring &folder) {
    const int before = checks;
    constexpr const wchar_t *names[]{L"SUNROOM", L"ORCHARD", L"COAST", L"ALPINE", L"POND"};
    constexpr double epsilon = 1e-6;
    const auto nearValue = [](double a, double b) { return std::abs(a - b) < epsilon; };
    const auto shape = [&](const Box &target) {
        const auto b = RoomArt::cover(target, 3.2);
        expect(nearValue(b.w, 3.2 * b.h) && b.w >= target.w - epsilon && b.h >= target.h - epsilon &&
                   (nearValue(b.w, target.w) || nearValue(b.h, target.h)) &&
                   nearValue(b.middle().x, target.middle().x) && nearValue(b.middle().y, target.middle().y),
               "room crop is centered, full bleed and undistorted");
    };
    for (const double dpi : {1., 1.25, 1.5, 2.})
        for (int i = 0; i <= 70; ++i)
            shape({7.5, 16., (320 + i * 27.) / dpi, 418. / dpi});
    for (const auto &size : {Size{380, 402}, Size{862, 409}, Size{1280, 400}, Size{1400, 350}, Size{2304, 360}}) {
        const double projected = .5 * size.high + .26 * std::max(double(size.high), size.wide / 3.2);
        expect(nearValue(RoomArt::startY(size.wide, size.high), std::min(projected, .88 * size.high)),
               "opening stance stays on the floor with room for paws on ultrawide displays");
    }
    const Box frame{7, 4, 691.2, 432};
    const Box hole = RoomArt::opening(frame), view = RoomArt::outside(frame);
    expect(nearValue(hole.x, frame.x + .28 * frame.w) && nearValue(hole.y, frame.y + .06 * frame.h) &&
               nearValue(hole.right(), frame.x + .72 * frame.w) &&
               nearValue(hole.bottom(), frame.y + .47 * frame.h) && nearValue(view.w, view.h * 3.2) &&
               nearValue(view.y, frame.y + .055 * frame.h) && nearValue(view.h, frame.h * .64) &&
               nearValue(view.middle().x, frame.middle().x),
           "window and view use the Blender camera coordinates");
    using Pixels = vector<uint8_t>;
    const auto render = [&](Size size, double dpi, const auto &draw) {
        auto target = studio.canvas(size);
        expect(target && target->page, "offscreen room surface");
        studio.clear(*target);
        Ui u(studio);
        u.begin(*target, dpi, 0, {});
        const bool ok = draw(u, Box{0, 0, size.wide / dpi, size.high / dpi});
        expect(u.end() && ok, "paint a real room image");
        Pixels data(size_t(size.wide) * size.high * 4);
        expect(studio.read(*target, size, data.data(), size.wide * 4), "read room image");
        return data;
    };
    const auto save = [&](const wstring &stem, const Pixels &data, Size size) {
        if (!folder.empty())
            expect(encode(folder + L"/" + stem + L".png", data.data(), size.wide, size.high),
                   "write room evidence");
    };
    // Compare the crop to the embedded image independently of the drawing
    // helper. Sample pixel centers and use bilinear reconstruction at the
    // target scale. This also catches switched scenes or inverted lighting.
    unsigned samples = 0;
    double largestMean = 0;
    const auto compare = [&](const Pixels &source, const Pixels &data, Size size) {
        const double scale = std::min(3840. / size.wide, 1200. / size.high);
        double error = 0;
        int count = 0;
        for (int y = 5; y < size.high - 5; y += 13)
            for (int x = 5; x < size.wide - 5; x += 13) {
                const auto at = &data[(y * size.wide + x) * 4];
                expect(at[3] == 255, "the photographic background is opaque");
                const double u = 1919.5 + (x + .5 - size.wide * .5) * scale;
                const double v = 599.5 + (y + .5 - size.high * .5) * scale;
                const auto first = &source[(int(v) * 3840 + int(u)) * 4];
                for (int c = 0; c < 3; ++c) {
                    const auto row = [&](int offset) {
                        return first[offset + c] + (u - int(u)) * (first[offset + c + 4] - first[offset + c]);
                    };
                    const double expected = row(0) + (v - int(v)) * (row(3840 * 4) - row(0));
                    error += std::abs(at[c] - expected);
                    ++count;
                }
            }
        samples += count / 3;
        largestMean = std::max(largestMean, error / count);
        if (error / count >= 2.)
            std::fprintf(stderr, "Crop %dx%d, mean RGB error %.3f\n", size.wide, size.high, error / count);
        expect(error / count < 2., "match reference room crop");
    };
    RoomArt art;
    unsigned frames = 0, photos = 0;
    for (bool dark : {false, true}) {
        const wstring suffix = dark ? L"_NIGHT" : L"_DAY";
        for (int i = 0; i <= RoomArt::Pond; ++i) {
            int w = 0, h = 0;
            const wstring label = wstring(names[i]) + suffix;
            const auto raw = decode(Resource::find((L"ROOM_" + label).c_str(), L"JPEG"), w, h);
            expect(w == 3840 && h == 1200 && raw.size() == size_t(w) * h * 4, "panorama resource");
            const auto uploads = art.uploads();
            for (const auto &[size, dpi] :
                 {std::pair{Size{380, 402}, 1.}, std::pair{Size{863, 409}, 1.25},
                  std::pair{Size{1400, 350}, 1.5}, std::pair{Size{1280, 400}, 2.}}) {
                const auto data = render(size, dpi, [&](Ui &u, const Box &b) {
                    return art.view(u, b, i, dark);
                });
                ++frames;
                compare(raw, data, size);
                if (size.wide == 1280)
                    save(label, data, size);
                expect(art.uploads() == uploads + 1, "resizing and DPI changes reuse the same JPEG");
            }
            const int slot = dark ? (i == RoomArt::Pond ? photo::Moonrise : -1)
                                  : i == RoomArt::Orchard ? photo::Meadow
                                  : i == RoomArt::Coast   ? photo::Sundown
                                  : i == RoomArt::Sunroom ? photo::Cabin
                                                         : -1;
            if (slot >= 0)
                for (const Size size : {Size{612, 394}, Size{612, 452}, Size{640, 200}}) {
                    const auto data = render(size, 1, [&](Ui &u, const Box &b) {
                        return photo::backdrop(art, u, photo::Scene(slot), b);
                    });
                    compare(raw, data, size);
                    expect(art.uploads() == uploads + 1, "photos use the matching camera and lighting");
                    ++photos;
                }
        }
        int w = 0, h = 0;
        const auto alpha = decode(Resource::find((L"ROOM_ALCOVE" + suffix).c_str(), L"PNG"), w, h);
        expect(w == 1920 && h == 1200 && alpha.size() == size_t(w) * h * 4, "alcove resource");
        size_t holes = 0, outside = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (alpha[(y * w + x) * 4 + 3] < 128) {
                    ++holes;
                    outside += x < .28 * w || x >= .72 * w || y < .06 * h || y >= .47 * h;
                }
        expect(holes > 50000 && !outside, "transparent aperture stays inside the window");
        const auto uploads = art.uploads();
        Pixels first;
        constexpr Size size{768, 480};
        for (int i = 0; i <= RoomArt::Pond; ++i) {
            auto data = render(size, 1.5, [&](Ui &u, const Box &b) {
                u.fill(b, u.look.page());
                return art.alcove(u, b, i, dark);
            });
            save(L"ALCOVE_" + wstring(names[i]) + suffix, data, size);
            if (!i)
                first = data;
            else if (i == RoomArt::Orchard)
                expect(data == first, "the sunroom looks into the orchard");
            else {
                int changed = 0, leak = 0;
                for (int y = 0; y < size.high; ++y)
                    for (int x = 0; x < size.wide; ++x) {
                        const int at = (y * size.wide + x) * 4;
                        if (std::memcmp(first.data() + at, data.data() + at, 4)) {
                            ++changed;
                            leak += x < .28 * size.wide - 1 || x > .72 * size.wide + 1 ||
                                    y < .06 * size.high - 1 || y > .47 * size.high + 1;
                        }
                    }
                expect(changed > 12000 && !leak, "only the view through the glass changes");
            }
        }
        expect(art.uploads() == uploads + 5, "one alcove and four distinct views per lighting state");
        // The settings wall uses both halves of the sheet. The library
        // header uses just the shelf. A swapped or empty crop is visible
        // even when the other page controls still render correctly.
        for (const bool wall : {false, true}) {
            const Size crop = wall ? Size{862, 500} : Size{206, 121};
            Home home;
            const auto data = render(crop, 1., [&](Ui &u, const Box &b) {
                u.look.dark = dark;
                home.paint(u, wall ? Home::Wall : Home::Album, b, 0, {173, 0});
                return home.paintings() == 1;
            });
            int left = 0, right = 0;
            const auto background = data.data() + (crop.wide / 2) * 4;
            for (int y = 0; y < crop.high; ++y)
                for (int x = 0; x < crop.wide; ++x) {
                    const auto p = data.data() + (y * crop.wide + x) * 4;
                    if (!wall ? p[3] > 128 : std::max({std::abs(p[0] - background[0]),
                                                      std::abs(p[1] - background[1]),
                                                      std::abs(p[2] - background[2])}) > 18) {
                        if (x < crop.wide / 2)
                            ++left;
                        else
                            ++right;
                    }
                }
            expect(left > 1000 && right > 1000, "both sides of the decoration are visible");
            save((wall ? L"WALL" : L"SHELF") + suffix, data, crop);
        }
    }
    // Repeated frame draws, invalid indices and a lighting change are
    // deliberately exercised after the cache contains the night pond.
    const auto uploads = art.uploads();
    const auto repeated = render({640, 400}, 1, [&](Ui &u, const Box &b) {
        for (int i = 0; i < 60; ++i)
            if (!art.alcove(u, b, 999, true))
                return false;
        return true;
    });
    expect(!repeated.empty() && art.uploads() == uploads, "sixty more frames with no image upload");
    std::printf("PASS %d scenery checks, %u Play crops, %u photo crops, 10 alcove views, %u RGB samples, "
                "max mean error %.3f, 4 decoration views, 60 warm frames with no texture uploads\n",
                checks - before, frames, photos, samples, largestMean);
}
