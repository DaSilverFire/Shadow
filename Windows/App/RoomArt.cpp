#include "RoomArt.hpp"
#include "Ui.hpp"

namespace win {
// All panoramas have a 32 x 10 orthographic camera. Centre cropping leaves
// the floor line at the same height across narrow and wide windows.
Box RoomArt::cover(const Box &b, double ratio) {
    const double h = std::max(b.h, b.w / ratio);
    return Box::around(b.middle(), h * ratio, h);
}

Box RoomArt::opening(const Box &b) {
    return {b.x + .28 * b.w, b.y + .06 * b.h, .44 * b.w, .41 * b.h};
}

Box RoomArt::outside(const Box &b) {
    const double h = .64 * b.h, w = h * panorama;
    return {b.middle().x - .5 * w, b.y + .055 * b.h, w, h};
}

ID2D1Bitmap1 *RoomArt::get(Ui &u, Surface &slot, int scene, bool night) {
    const bool window = &slot == &frame;
    const int key = 2 * scene + int(night);
    if (slot.key == key)
        return slot.image.get();
    // Drop the previous texture before decoding the next one. A damaged
    // resource should not cause another full decode on every animation tick.
    slot.image = nullptr;
    slot.key = key;
    static constexpr const wchar_t *scenes[]{L"SUNROOM", L"ORCHARD", L"COAST", L"ALPINE", L"POND"};
    const wstring name = wstring(L"ROOM_") + (window ? L"ALCOVE" : scenes[scene]) +
                         (night ? L"_NIGHT" : L"_DAY");
    int w = 0, h = 0;
    const auto pixels = decode(Resource::find(name.c_str(), window ? L"PNG" : L"JPEG"), w, h);
    if (pixels.empty() || w != (window ? 1920 : 3840) || h != 1200)
        return nullptr;
    const auto format = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    if (FAILED(u.studio.pen()->CreateBitmap({UINT(w), UINT(h)}, pixels.data(), UINT(w * 4), &format,
                                            slot.image.put())))
        return nullptr;
    ++loaded;
    return slot.image.get();
}

bool RoomArt::view(Ui &u, const Box &b, int scene, bool night) {
    if (b.w <= 0 || b.h <= 0)
        return false;
    auto *image = get(u, landscape, std::clamp(scene, int(Sunroom), int(Pond)), night);
    if (!image)
        return false;
    u.clip(b);
    u.picture(image, cover(b, panorama));
    u.unclip();
    return true;
}

bool RoomArt::alcove(Ui &u, const Box &b, int scene, bool night) {
    if (b.w <= 0 || b.h <= 0)
        return false;
    auto *image = get(u, frame, 0, night);
    if (!image)
        return false;
    // The alpha in the room supplies the arch, panes and curtains. Restrict
    // the scenery to the opening so it cannot leak past the room's edges.
    u.clip(opening(b));
    const bool seen = view(u, outside(b), scene == Sunroom ? Orchard : scene, night);
    u.unclip();
    u.picture(image, b);
    return seen;
}
} // namespace win
