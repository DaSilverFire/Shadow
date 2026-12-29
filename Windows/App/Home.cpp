// At home. Windows counterpart of PetRoom.swift and RoomDetails.swift.
// Draw on a DPI-sized offscreen canvas only when the room actually changes.
#include "Home.hpp"

namespace win {
namespace {
Colour rgb(unsigned n, double a = 1) {
    return {float(n >> 16 & 255) / 255, float(n >> 8 & 255) / 255, float(n & 255) / 255, float(a)};
}
using Matrix = D2D1::Matrix3x2F;

struct Painter {
    Ui &u;
    const int scene;
    const bool night;
    Ref<ID2D1Bitmap1> details;
    template <class F>
    void at(double x, double y, double s, F f, double angle = 0) {
        Matrix before;
        auto *pen = u.studio.pen();
        pen->GetTransform(&before);
        const auto m = Matrix::Scale(float(s), float(s)) *
                       Matrix::Rotation(float(angle * 180 / pi)) *
                       Matrix::Translation(float(x), float(y));
        pen->SetTransform(m * before);
        f();
        pen->SetTransform(before);
    }
    // Store fading colors in premultiplied BGRA just like the portraits. Some
    // Direct2D backends otherwise add the RGB of completely transparent stops.
    template <class Sample> void fade(Box b, int w, int h, Sample pixel) {
        vector<uint8_t> data(size_t(w * h) * 4);
        auto *dst = data.data();
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const auto c = pixel(x, y);
                for (float v : {c.b, c.g, c.r, 1.f})
                    *dst++ = uint8_t(std::lround(255 * c.a * v));
            }
        const auto how = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        Ref<ID2D1Bitmap1> picture;
        if (SUCCEEDED(u.studio.pen()->CreateBitmap({UINT(w), UINT(h)}, data.data(), UINT(w * 4), &how,
                                                   picture.put())))
            u.picture(picture.get(), b);
    }
    void veil(Box b, Colour from, Colour to, bool down) {
        fade(b, down ? 2 : 128, down ? 128 : 2,
             [=](int x, int y) { return mix(from, to, (down ? y : x) / 127.); });
    }
    // The shelf and painting share a small sheet. Decode it only while
    // rebuilding the cached header or side walls, once for both cutouts.
    void accent(bool shelf) {
        const int split = 832 / 3;
        if (!details) {
            int w = 0, h = 0;
            const auto name = night ? L"ROOM_ACCENTS_NIGHT" : L"ROOM_ACCENTS_DAY";
            const auto bytes = decode(Resource::find(name, L"PNG"), w, h);
            if (bytes.empty() || w != 832 || h != 520)
                return;
            const auto format = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_NONE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
            if (FAILED(u.studio.pen()->CreateBitmap({UINT(w), UINT(h)}, bytes.data(), UINT(w * 4),
                                                    &format, details.put())))
                return;
        }
        const D2D1_RECT_F crop = {shelf ? float(split) : 0.f, 104.f, shelf ? 832.f : float(split), 416.f};
        const float w = shelf ? 206.f : 102.f, h = w * 312.f / (crop.right - crop.left);
        const float top = -h * (shelf ? .7f : .5f);
        const D2D1_RECT_F box{-w / 2, top, w / 2, top + h};
        u.studio.pen()->DrawBitmap(details.get(), &box, 1.f, D2D1_INTERPOLATION_MODE_LINEAR, &crop, nullptr);
    }
    // The room is a single 16 x 10 camera. Translate it with the pet's
    // standing point and only scale it uniformly. Fade the seams into the
    // surrounding page, leaving the mat and the window clear.
    void seat(double w, double h, double x, double y, bool home) {
        const double height = home ? 466. : std::clamp(w / RoomArt::aspect, 442., 482.);
        const double width = height * RoomArt::aspect;
        const Box room{x - width / 2, y - height * RoomArt::paws, width, height};
        if (!u.studio.rooms.alcove(u, room, scene, night))
            return;
        const auto paper = u.look.page(), clear = with(u.look.ground(), 0);
        if (home) {
            // The left inspector ends just before the near side of the mat.
            const double left = x - 296;
            u.fill({0, 0, left, h}, paper);
            veil({left, 0, 40, h}, paper, with(u.look.ground(), .93), false);
            veil({left + 40, 0, 103, h}, with(u.look.ground(), .93), clear, false);
        } else if (room.x >= 0) {
            veil({room.x - 1, 0, 66, h}, paper, clear, false);
        }
        if (room.right() < w + 1)
            veil({room.right() - 65, 0, 66, h}, clear, paper, false);
        if (room.y > -2)
            veil({0, room.y - 1, w, 62}, paper, clear, true);
        if (room.bottom() < h + 2)
            veil({0, y + 39, w, room.bottom() - y - 38}, clear, paper, true);
    }
    void desk(double w, double h) {
        const auto paper = u.look.card();
        u.fill({0, 0, w, h}, paper);
        const double height = std::max(h * 1.29, w * .315);
        const double width = height * RoomArt::aspect;
        const Box room{w * .694 - width / 2, h * .93 - height * RoomArt::paws, width, height};
        if (u.studio.rooms.alcove(u, room, scene, night)) {
            const double left = std::max(w * .28, room.x + 1);
            u.fill({0, 0, left, h}, paper);
            const Colour clear{paper.r, paper.g, paper.b, 0};
            veil({left, 0, w * .58 - left, h}, paper, clear, false);
            if (room.right() < w)
                veil({room.right() - 24, 0, 24, h}, clear, paper, false);
        }
    }
    void wall(double w, double h, double side) {
        if (side < 92)
            return;
        const double k = std::min(1., (side - 22) / 182);
        for (double x = 7; x < side - 4; x += 31) {
            const auto shade = rgb(night ? 0xeebbf1 : 0xc07846, (1 - x / side) * .045);
            u.fill({x, 0, 15, h}, shade);
            u.fill({w - x - 15, 0, 15, h}, shade);
        }
        at(side / 2, h * .43, std::min(1.05, k * 1.54), [&] { accent(false); }, -.032);
        at(w - side / 2, h * .52, k * .81, [&] { accent(true); });
    }
    // Cut the four corners in the cache, without clipping the animated tail.
    void corners(double w, double h, double radius, bool topOnly) {
        if (radius <= 0)
            return;
        const double r = std::min({radius, w * .5, h * .5});
        for (double dx : {-1., 1.})
            for (double dy : {-1., 1.}) {
                if (topOnly && dy > 0)
                    continue;
                const Spot p{dx < 0 ? 0. : w, dy < 0 ? 0. : h};
                vector<Spot> points{p};
                for (int i = 0; i <= 24; ++i) {
                    const double a = pi * .5 * i / 24;
                    points.push_back(
                        {p.x - dx * r * (1 - std::cos(a)), p.y - dy * r * (1 - std::sin(a))});
                }
                u.shape(points, u.look.page());
            }
    }
};
} // namespace

void Home::paint(Ui &u, Space space, Box b, int scene, Spot center, double scale, double radius) {
    if (b.w <= 0 || b.h <= 0 || scale <= 0)
        return;
    // Cap backing memory on large displays. Keep a single current surface, not a gallery of old sizes.
    const double density =
        std::min({std::max(2., u.k), 4096. / b.w, 4096. / b.h, std::sqrt(9000000. / (b.w * b.h))});
    const Size pixels{std::max(1, int(std::ceil(b.w * density))),
                      std::max(1, int(std::ceil(b.h * density)))};
    const Key key{space,    pixels, scene,  u.look.dark, center.x,
                  center.y, scale,  radius, density,     u.look.eye};
    if (!layer || !(last == key)) {
        u.lift();
        if (!layer || layer->size != pixels)
            layer = u.studio.canvas(pixels);
        if (layer) {
            u.studio.clear(*layer);
            Ui ink(u.studio);
            ink.begin(*layer, density * scale, u.now, u.look);
            Painter p{ink, scene, u.look.dark};
            const double w = pixels.wide / (density * scale), h = pixels.high / (density * scale);
            if (space != Album)
                ink.fill({0, 0, w, h}, u.look.page());
            switch (space) {
            case Album: {
                const double k = std::min(w / 206, h / 121);
                p.at(w * .5, h - 30 * k, k, [&] { p.accent(true); });
                break;
            }
            case Wall:
                p.wall(w, h, center.x);
                break;
            case Desk:
                p.desk(w, h);
                break;
            default:
                p.seat(w, h, center.x / scale, center.y / scale, space == Seat);
                break;
            }
            p.corners(w, h, radius / scale, space == Desk);
            if (!ink.end())
                layer.reset();
            last = key;
            ++draws;
        }
        u.lower();
    }
    if (layer)
        u.picture(layer->page.get(), b);
}
} // namespace win
