#include "Sight.hpp"

namespace win {
void GameSight::place(double u, double v) {
    x = std::isfinite(u) ? std::clamp(u, 0., 1.) : .5;
    y = std::isfinite(v) ? std::clamp(v, 0., 1.) : .5;
}
void GameSight::sanitize() {
    size = std::isfinite(size) ? std::clamp(size, 14., 54.) : 28;
    opacity = std::isfinite(opacity) ? std::clamp(opacity, 25., 100.) : 95;
    place(x, y);
}
std::optional<GameSight::Target> GameSight::target(const RECT &game, const vector<Display> &displays) const {
    const double width = double(game.right) - game.left, height = double(game.bottom) - game.top;
    if (width <= 40 || height <= 40)
        return {};
    // At 100% stay on the last physical pixel of this window, even on a monitor seam.
    POINT p{std::min(game.right - 1, std::lround(game.left + x * width)),
            std::min(game.bottom - 1, std::lround(game.top + y * height))};
    for (const auto &d : displays) {
        const SCDisplay &a = d.limits;
        const RECT screen{LONG(a.left), LONG(a.top), LONG(a.left + a.width), LONG(a.top + a.height)};
        RECT viewport{};
        if (PtInRect(&screen, p) && IntersectRect(&viewport, &screen, &game))
            return Target{p, viewport, d.scale};
    }
    return {};
}

std::shared_ptr<Studio::Canvas> SightArt::picture(Studio &studio, const Cat &cat, const GameSight &s, double scale) {
    const int half = int(std::ceil(s.radius() * scale)), side = half * 2;
    if (image && serial == cat.serial && style.sameArt(s) && image->size.wide == side)
        return image;
    auto page = studio.canvas({side, side});
    if (!page)
        return {};
    const double k = half / s.radius();
    studio.clear(*page);
    if (s.shape == GameSight::Pet) {
        const double dir = s.right ? -1 : 1;
        SCPortrait p{};
        sc_model_flourish(cat.motion(), SCFlourishHook, .624, dir, .05, .12 * dir, s.size * 1.12 * k, &p);
        const float *a = p.pools[dir > 0 ? 3 : 5];
        const double u = a[0] * std::cos(p.yaw) - a[1] * std::sin(p.yaw);
        const double v = a[0] * std::sin(p.yaw) + a[1] * std::cos(p.yaw);
        const double high = v * std::sin(p.elevation) + a[2] * std::cos(p.elevation);
        const double x = half - u * p.span - dir * (4 + s.size * .112) * k;
        const double y = half + high * p.span + s.size * .043 * k;
        p.markCount = p.poolCount = 0;
        if (!studio.draw(cat, p, *page, x, y))
            return {};
    }
    auto *pen = studio.pen();
    Ref<ID2D1SolidColorBrush> brush;
    Ref<ID2D1StrokeStyle> round;
    const auto cap = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    if (FAILED(pen->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), brush.put())) ||
        FAILED(static_cast<ID2D1Factory *>(studio.shapes())->CreateStrokeStyle(cap, nullptr, 0, round.put())))
        return {};
    D2D1_MATRIX_3X2_F was;
    pen->GetTransform(&was);
    pen->SetTarget(page->page.get());
    pen->BeginDraw();
    pen->SetTransform(D2D1::Matrix3x2F::Scale(float(k), float(k)) * D2D1::Matrix3x2F::Translation(float(half), float(half)));
    const auto rgb = Finish::rgb(s.color.value_or(GameSight::mint));
    const auto dark = D2D1::ColorF(.052f, .039f, .098f, .95f), ink = D2D1::ColorF(rgb[0], rgb[1], rgb[2]);
    const float r = float(s.size * .5), width = std::max(1.f, r / 8);
    for (bool outer : {true, false}) {
        brush->SetColor(outer ? dark : ink);
        const float line = width + (outer ? 2 : 0);
        if (s.shape == GameSight::Ring)
            pen->DrawEllipse({{0, 0}, .78f * r, .78f * r}, brush.get(), line);
        if (s.shape == GameSight::Cross)
            for (float sign : {-1.f, 1.f}) {
                const float a = sign * std::max(.32f * r, 3.2f), b = r * sign;
                pen->DrawLine({a, 0}, {b, 0}, brush.get(), line, round.get());
                pen->DrawLine({0, a}, {0, b}, brush.get(), line, round.get());
            }
        if (s.shape == GameSight::Paw) {
            const float toe = .168f * r + (outer ? 1 : 0);
            for (float sign : {-1.f, 1.f}) {
                pen->FillEllipse({{.27f * r * sign, -.70f * r}, toe, toe}, brush.get());
                pen->FillEllipse({{.72f * r * sign, -.33f * r}, toe, toe}, brush.get());
            }
            Ref<ID2D1PathGeometry> curve;
            Ref<ID2D1GeometrySink> sink;
            if (SUCCEEDED(studio.shapes()->CreatePathGeometry(curve.put())) && SUCCEEDED(curve->Open(sink.put()))) {
                sink->BeginFigure({-.47f * r, .38f * r}, D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddBezier(D2D1::BezierSegment({-.41f * r, .85f * r}, {.41f * r, .85f * r}, {.47f * r, .38f * r}));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                if (SUCCEEDED(sink->Close()))
                    pen->DrawGeometry(curve.get(), brush.get(), line, round.get());
            }
        }
    }
    const float dot = s.shape == GameSight::Dot ? std::max(1.25f, r * .24f) : std::max(.9f, width * .77f);
    brush->SetColor(dark);
    pen->FillEllipse({{0, 0}, dot + 1, dot + 1}, brush.get());
    brush->SetColor(ink);
    pen->FillEllipse({{0, 0}, dot, dot}, brush.get());
    pen->SetTransform(was);
    const HRESULT result = pen->EndDraw();
    pen->SetTarget(nullptr);
    if (FAILED(result))
        return {};
    style = s;
    serial = cat.serial;
    image = page;
    return image;
}
} // namespace win
