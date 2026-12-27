#include "Loading.hpp"

namespace win {
bool LoadingArt::draw(Studio &studio, Studio::Canvas &dest, const Cat &cat, const SCPortrait &p, D2D1_POINT_2F root, const LoadingChase &chase) {
    const double tile = p.span * 4.76;
    const int side = std::clamp(int(std::ceil(tile * .42 / 16)) * 16, 48, 224);
    if (serial != cat.serial || pixels != side) {
        clear();
        serial = cat.serial;
        pixels = side;
        if (cat.imported) {
            const auto &points = cat.imported->vertices;
            int count = 0;
            for (size_t n = 0; n < points.size(); n += std::max<size_t>(1, points.size() / 96)) {
                const uint32_t rg = uint32_t(points[n].uv[0]);
                ink[0] += float(rg >> 8);
                ink[1] += float(rg & 255);
                ink[2] += points[n].uv[1];
                ++count;
            }
            for (auto &v : ink)
                v /= std::max(1, count) * 255.f;
        } else {
            const auto finish = cat.finish.appearance(cat.family);
            const auto *design = finish.design(cat.name);
            ink = Finish::rgb(finish.coat.value_or(design ? design->info.coat : sc_model_ink(cat.model)));
        }
    }
    const bool splitting = chase.spread < .99;
    const auto frame = [&](LoadingChase::Runner r) { return size_t(splitting && r.pull < .275 ? 0 : r.frame); };
    joined = false;
    for (int i = 0; i < chase.count; ++i) {
        const auto r = chase.runner(i);
        if ((!splitting && r.opacity <= .002) || poses[frame(r)])
            continue;
        const double t = double(frame(r)) / chase.frames;
        auto pic = studio.canvas({side, side});
        if (!pic)
            return false;
        SCPortrait pose{};
        sc_model_portrait(cat.motion(), SCRun, t, 1.39 + .073 * std::sin(2 * pi * t), side * .619, &pose);
        pose.poolCount = pose.markCount = 0;
        studio.clear(*pic);
        if (!studio.draw(cat, pose, *pic, side * .51, side * .711))
            return false;
        poses[frame(r)] = std::move(pic);
    }
    const float cx = root.x, cy = root.y - float(tile * .225);
    if (chase.opacity() > .001 && (!main || chase.spread < .49)) {
        const int large = int(std::ceil(tile * 1.28));
        if (!main || main->size.wide != large)
            main = studio.canvas({large, large});
        if (!main)
            return false;
        studio.clear(*main);
        if (!studio.draw(cat, p, *main, large * .5, large * .5 + tile * .225))
            return false;
    }
    if (splitting) {
        static_assert(LoadingChase::count == 5);
        Studio::Drops d;
        const double squash = chase.squash();
        d.poses[0][0] = float(chase.extension());
        d.poses[0][1] = float(chase.opacity());
        d.poses[0][2] = float(chase.scale() * (1 + squash));
        d.poses[0][3] = float(chase.scale() * (1 - squash));
        std::copy(ink.begin(), ink.end(), d.poses[1]);
        d.poses[1][3] = float(1 / tile);
        d.bounds[0] = cx;
        d.bounds[1] = cy;
        d.bounds[2] = float(1 / tile);
        ID3D11ShaderResourceView *pictures[6]{};
        for (int i = 0; i < chase.count; ++i) {
            const auto r = chase.runner(i);
            auto *pose = d.poses[2 + 2 * i], *state = d.poses[3 + 2 * i];
            pose[0] = float(r.x);
            pose[1] = float(-r.y);
            pose[2] = float(std::cos(r.angle));
            pose[3] = float(-std::sin(r.angle));
            state[0] = float(r.pull);
            state[1] = float(r.scale);
            state[2] = float(r.opacity);
            state[3] = float(i) / chase.count;
            pictures[i + 1] = poses[frame(r)]->view.get();
        }
        pictures[0] = main ? main->view.get() : pictures[1];
        if (studio.liquid(dest, d, pictures)) {
            joined = true;
            return true;
        }
    } else
        main.reset();
    // At full spread only the five cached sprites remain. This is also
    // the fallback when a display driver declines the optional shader.
    auto *pen = studio.pen();
    D2D1_MATRIX_3X2_F was;
    pen->GetTransform(&was);
    pen->SetTarget(dest.page.get());
    pen->BeginDraw();
    const auto place = [&](const Studio::Canvas &source, double x, double y, double d, double a, double opacity) {
        const float half = float(d / 2);
        const auto box = D2D1::RectF(-half, -half, half, half);
        pen->SetTransform(D2D1::Matrix3x2F::Rotation(float(a * 180 / pi)) * D2D1::Matrix3x2F::Translation(float(x), float(y)));
        pen->DrawBitmap(source.page.get(), &box, float(opacity), D2D1_INTERPOLATION_MODE_LINEAR, nullptr, nullptr);
    };
    if (chase.opacity() > .001)
        place(*main, cx, cy, main->size.wide * chase.scale(), 0, chase.opacity());
    for (int i = 0; i < chase.count; ++i) {
        const auto r = chase.runner(i);
        if (r.opacity > .002)
            place(*poses[frame(r)], cx + r.x * tile, cy + r.y * tile, tile * r.scale, r.angle, r.opacity);
    }
    pen->SetTransform(was);
    const HRESULT result = pen->EndDraw();
    pen->SetTarget(nullptr);
    return SUCCEEDED(result);
}
} // namespace win
