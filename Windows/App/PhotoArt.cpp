// The four room photo scenes use the same room camera as Play. The caption,
// paper border and the pet's contact shadows are rendered separately.
#include "PhotoLens.hpp"
#include "NewYearArt.hpp"

namespace win::photo {
namespace {
using Matrix = D2D1::Matrix3x2F;
Colour rgb(unsigned n, double a = 1) {
    return {float(n >> 16 & 255) / 255, float(n >> 8 & 255) / 255, float(n & 255) / 255, float(a)};
}

struct Artist {
    Ui &u;
    std::map<unsigned, Art> lights;
    explicit Artist(Ui &ui) : u(ui) {}

    template <class F>
    void at(double x, double y, double s, F draw, double angle = 0, bool mirror = false) {
        auto *pen = u.studio.pen();
        Matrix before;
        pen->GetTransform(&before);
        const auto local = Matrix::Scale(float(mirror ? -s : s), float(s)) *
                           Matrix::Rotation(float(angle * 180 / pi)) *
                           Matrix::Translation(float(x), float(y));
        pen->SetTransform(local * before);
        draw();
        pen->SetTransform(before);
    }
    void oval(double x, double y, double rx, double ry, unsigned n, double a = 1) {
        u.oval({x, y}, rx, ry, rgb(n, a));
    }
    // All contact shadows in a picture share a premultiplied bitmap.
    void glow(double x, double y, double r, unsigned n, double opacity, double squash = 1) {
        auto &light = lights[n];
        if (!light) {
            constexpr int side = 128;
            vector<uint8_t> data(side * side * 4);
            auto *dst = data.data();
            for (int j = 0; j < side; ++j)
                for (int i = 0; i < side; ++i) {
                    const double d = std::hypot(2. * i / (side - 1) - 1, 2. * j / (side - 1) - 1);
                    const auto color = rgb(n, std::max(0., 1 - d));
                    for (float v : {color.b, color.g, color.r, 1.f})
                        *dst++ = uint8_t(std::lround(255 * color.a * v));
                }
            light = u.art(data.data(), side, side, 4 * side, 1, .5, .5);
        }
        if (light)
            u.picture(light.levels.front().picture.get(), Box::around({x, y}, 2 * r, 2 * r * squash),
                      opacity);
    }
    void spark(double x, double y, double r, unsigned n, double a = 1) {
        at(x, y, r, [&] {
            u.shape({{0, -1},
                     {.22, -.24},
                     {.79, 0},
                     {.22, .24},
                     {0, 1},
                     {-.22, .24},
                     {-.79, 0},
                     {-.22, -.24}},
                    rgb(n, a));
        });
    }
};
} // namespace

bool paintNewYear(Ui &u, const Box &b, int year, double seconds) {
    if (!(b.w > 0 && b.h > 0))
        return false;
    vector<SCNewYearMark> marks(SCNewYearLimit);
    const int n = sc_new_year_draw(marks.data(), SCNewYearLimit, seconds, year, 0);
    if (!n)
        return false;

    // One stroke style for the hundreds of individual comets and window lights.
    // The photo can be generated many times while the user previews a burst.
    auto pen = static_cast<ID2D1RenderTarget *>(u.studio.pen());
    Ref<ID2D1SolidColorBrush> brush;
    Ref<ID2D1StrokeStyle> stroke;
    const auto style = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                   D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    if (FAILED(pen->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), brush.put())) ||
        FAILED(static_cast<ID2D1Factory *>(u.studio.shapes())->CreateStrokeStyle(style, nullptr, 0, stroke.put())))
        return false;
    Artist art(u);
    Matrix saved;
    pen->GetTransform(&saved);
    u.clip(b);
    pen->SetTransform(Matrix::Scale(float(b.w / 612), float(b.h / 400)) *
                      Matrix::Translation(float(b.x), float(b.y)) * saved);
    for (int i = 0; i < n; ++i) {
        const auto &m = marks[size_t(i)];
        const auto ink = rgb(m.rgb, m.alpha);
        const D2D1_POINT_2F center{m.x, m.y};
        switch (m.kind) {
        case SCNewYearLine:
            brush->SetColor(D2D1::ColorF(ink.r, ink.g, ink.b, ink.a));
            pen->DrawLine(center, {m.u, m.v}, brush.get(), m.width, stroke.get());
            // Some D2D implementations ignore the cap on a single segment.
            // Explicit endpoints close gaps where one gold stroke meets another.
            if (m.alpha == 1 && m.width >= 1) {
                u.disc({m.x, m.y}, m.width * .5, ink);
                u.disc({m.u, m.v}, m.width * .5, ink);
            }
            break;
        case SCNewYearDisc: u.oval({m.x, m.y}, m.u, m.v, ink); break;
        case SCNewYearRect: u.fill({m.x, m.y, m.u, m.v}, ink); break;
        case SCNewYearTri: u.shape({{m.x, m.y}, {m.u, m.v}, {m.width, m.height}}, ink); break;
        case SCNewYearSpark: art.spark(m.x, m.y, m.u, m.rgb, m.alpha); break;
        case SCNewYearWash: u.blend({m.x, m.y, m.u, m.v}, ink, rgb(m.endRGB, m.alpha), true); break;
        case SCNewYearGlow:
            // Premultiplied masks keep the same soft falloff on renderers
            // that ignore the transparent outer stop of a radial brush.
            if (m.u > 0 && m.v > 0)
                art.glow(m.x, m.y, m.u, m.rgb, m.alpha, m.v / m.u);
            break;
        }
    }
    pen->SetTransform(saved);
    u.unclip();
    return true;
}

bool backdrop(RoomArt &art, Ui &u, Scene scene, const Box &bounds) {
    static constexpr RoomArt::Scene views[]{RoomArt::Pond, RoomArt::Orchard, RoomArt::Coast,
                                           RoomArt::Sunroom};
    static_assert(std::size(views) == Sticker);
    return scene >= Moonrise && scene < Sticker &&
           art.view(u, bounds, views[scene], scene == Moonrise);
}

void caption(Ui &u, const wstring &text) {
    const auto type = u.fitted(text, {34, 850}, 446, .10);
    u.words(text, {97, 420, 446, 46}, type, rgb(0x493143), Side::Middle);
    Artist art(u);
    for (double x : {50., 590.}) {
        art.at(
            x, 446, 1.13,
            [&] {
                art.oval(-4, 3, 6, 5, 0xbf6c45);
                art.oval(4, 3, 6, 5, 0xbf6c45);
                art.oval(0, 0, 7, 5, 0xbf6c45);
                for (int i = 0; i < 4; ++i)
                    art.oval(-10.5 + 7 * i, i == 0 || i == 3 ? -5 : -10, 2.7, 3.9, 0xbf6c45);
            },
            -.18);
        art.spark(x - 20, 437, 4.5, 0xe8a449);
        art.spark(x + 22, 446, 6, 0xe8a449);
    }
}

void shadows(Ui &u, Box box, const vector<Contact> &contacts) {
    Artist art(u);
    for (const auto &p : contacts) {
        const double rx = std::max(.01, box.w * p.rx), ry = std::max(.01, box.h * p.ry);
        art.glow(box.x + p.x * box.w, box.y + p.y * box.h, rx, 0x281431, p.weight, ry / rx);
    }
}
} // namespace win::photo
