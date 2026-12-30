#include "CursorArrows.hpp"
#include "Pointer.hpp"

namespace win {
ArrowHint dividerShape(const vector<uint8_t> &mask, int w, int h, POINT hot) {
    if (w <= 0 || h <= 0 || w > 256 || h > 256 || mask.size() != size_t(w * h))
        return {};
    int left = w, top = h, right = -1, bottom = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (mask[size_t(y * w + x)]) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
    const int wide = right - left + 1, high = bottom - top + 1;
    const bool column = wide > high;
    const int a = std::max(wide, high), b = std::min(wide, high);
    const int dx = (left + right + 1) / 2 - hot.x, dy = (top + bottom + 1) / 2 - hot.y;
    if (a < 12 || b < 9 || a < b * 1.06 || a > b * 1.75 || std::abs(dx) > wide * .16 ||
        std::abs(dy) > high * .16)
        return {};
    // Look for the two long parallel rails and opposing short arrows. This
    // distinguishes an app-supplied resize grip from text, a pen or a cross.
    const auto on = [&](int u, int v) {
        const int x = left + (column ? u : v), y = top + (column ? v : u);
        return mask[size_t(y * w + x)] != 0;
    };
    int bars = 0, wings[2] = {}, shafts[2] = {};
    bool bar = false;
    for (int u = 0; u < a; ++u) {
        int load = 0, middle = 0;
        for (int v = 0; v < b; ++v)
            if (on(u, v)) {
                ++load;
                if (std::abs(v + .5 - b * .5) < b * .13)
                    ++middle;
            }
        const bool tall = load >= b * .74;
        if (tall && std::abs(u + .5 - a * .5) > a * .19)
            return {};
        if (tall && !bar)
            ++bars;
        bar = tall;
        if (std::abs(u + .5 - a * .5) >= a * .19) {
            const int side = u < a / 2 ? 0 : 1;
            wings[side] += load;
            if (middle)
                ++shafts[side];
        }
    }
    if (bars != 2 || std::min(wings[0], wings[1]) < b * .5 || std::min(shafts[0], shafts[1]) < a * .12 ||
        std::min(wings[0], wings[1]) < std::max(wings[0], wings[1]) * .46)
        return {};
    return {column ? Arrow::Column : Arrow::Row, wide, high, dx, dy};
}
// Recognise common viewer tools by the distribution of ink in thirds,
// relative to the cursor's own hot spot. This also works with scaled and
// monochrome images. Unknown shapes must still trigger game detection.
ArrowHint clientShape(const vector<uint8_t> &mask, const vector<uint8_t> &tone, int w, int h, POINT hot,
                      bool desktopApp) {
    if (w < 1 || h < 1 || w > 256 || h > 256 || mask.size() != size_t(w) * h || hot.x < 0 || hot.y < 0 ||
        hot.x >= w || hot.y >= h)
        return {};
    if (auto div = dividerShape(mask, w, h, hot); div.split())
        return div;
    int l = w, t = h, r = -1, b = -1, ink = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (mask[y * w + x]) {
                l = std::min(x, l);
                t = std::min(y, t);
                r = std::max(x, r);
                b = std::max(y, b);
                ++ink;
            }
    const int a = r - l + 1, d = b - t + 1;
    if (a < 6 || d < 6 || ink < 20 || ink >= a * d * .964 || hot.x < l - 1 || hot.y < t - 1 ||
        hot.x > r + 1 || hot.y > b + 1)
        return {};
    const double aspect = double(a) / d, hx = double(hot.x - l) / a, hy = double(hot.y - t) / d;
    if (aspect < .33 || aspect > 3.25)
        return {};
    double zone[9] = {};
    // Split the few pixels straddling a grid line proportionally.
    for (int y = 0; y < d; ++y)
        for (int x = 0; x < a; ++x)
            if (mask[(t + y) * w + l + x]) {
                for (int j = 3 * y / d; j <= (3 * y + 2) / d; ++j)
                    for (int i = 3 * x / a; i <= (3 * x + 2) / a; ++i)
                        zone[3 * j + i] += (std::min(3 * y + 3, d * (j + 1)) - std::max(3 * y, d * j)) *
                                           (std::min(3 * x + 3, a * (i + 1)) - std::max(3 * x, a * i));
            }
    for (double &z : zone)
        z *= 100. / (a * d);
    Arrow role = Arrow::None;
    double best = desktopApp ? 3100 : 1575;
    const auto match = [&](Arrow kind, double ratio, double x, double y, std::array<int, 9> area) {
        if (std::abs(x - hx) > .16 || std::abs(y - hy) > .16 || std::abs(aspect / ratio - 1) > .23)
            return;
        const auto sq = [](double a) { return a * a; };
        double loss = sq(102 * (aspect / ratio - 1)) + sq(186 * (x - hx)) + sq(186 * (y - hy));
        for (int i = 0; i < 9; ++i)
            loss += sq(zone[i] - area[i]);
        if (loss < best)
            role = kind, best = loss;
    };
    match(Arrow::ZoomOut, 1, .38, .38, {72, 88, 9, 88, 100, 18, 9, 18, 45});
    match(Arrow::Grab, 1, .56, .56, {22, 86, 53, 64, 100, 92, 31, 100, 47});
    match(Arrow::Grab, 1, .5, .5, {41, 86, 50, 78, 100, 91, 31, 100, 53});
    match(Arrow::Grabbing, 1, .5, .43, {40, 88, 51, 92, 100, 94, 63, 100, 46});
    match(Arrow::Grabbing, 1.18, .46, .27, {64, 90, 75, 87, 100, 92, 45, 100, 58});
    match(Arrow::Link, .89, .31, 0, {41, 36, 10, 88, 100, 100, 72, 100, 91});
    match(Arrow::Alias, .68, 0, .09, {56, 30, 84, 100, 79, 17, 24, 68, 5});
    match(Arrow::Copy, .71, 0, .05, {69, 20, 60, 100, 80, 9, 20, 69, 6});
    match(Arrow::Cell, 1, .47, .47, {36, 100, 28, 100, 100, 100, 28, 100, 36});
    match(Arrow::VerticalText, 2.57, .5, .43, {17, 0, 17, 45, 43, 45, 17, 0, 17});
    // Rotate the horizontal and diagonal pan patterns into all 8 directions.
    const auto pan = [&](double ratio, double px, double py, std::array<int, 9> q) {
        for (int n = 0; n < 4; ++n) {
            match(Arrow::Pan, ratio, px, py, q);
            q = {q[6], q[3], q[0], q[7], q[4], q[1], q[8], q[5], q[2]};
            const double next = 1. - py;
            py = px;
            px = next;
            ratio = 1. / ratio;
        }
    };
    pan(1.3, .23, .5, {33, 47, 58, 100, 77, 100, 33, 47, 58});
    pan(1., .27, .27, {93, 56, 15, 56, 71, 98, 15, 98, 100});
    // A solid disc alone isn't enough evidence of a desktop tool in a game.
    match(Arrow::Pan, 1, .5, .5, {61, 99, 61, 99, 100, 99, 61, 99, 61});
    // A scaled pan disc can lose more edge pixels on Windows than on the
    // original 32 px resource. Its origin is precisely at the centre of
    // the canvas and its diameter is about 22/32 of it. The closed hand
    // is about 14/32, below and to the side of the canvas centre.
    const bool centered = std::abs(2 * hot.x - w) <= 1 && std::abs(2 * hot.y - h) <= 1;
    const bool disc = centered && a >= .61 * w && a <= .78 * w && d >= .61 * h && d <= .78 * h &&
                      std::abs(aspect - 1.) <= .09 && std::abs(hx - .5) < .09 &&
                      std::abs(hy - .5) < .09 && ink >= .615 * a * d && ink <= .9 * a * d &&
                      zone[4] >= 90;
    if (disc) {
        if (!desktopApp)
            return {};
        role = Arrow::Pan;
    }
    if (!desktopApp && role == Arrow::Pan && ink > .74 * a * d)
        return {};
    if (role == Arrow::ZoomOut && tone.size() == mask.size()) {
        // Both lenses have the same alpha mask. Test the vertical stroke
        // above and below the horizontal line, independent of inversion.
        const auto luminance = [&](double x, double y) {
            return int(tone[(t + int(y * d)) * w + l + int(x * a)]);
        };
        double contrast = 0;
        for (double y : {.245, .485})
            contrast += std::abs(luminance(.35, y) - luminance(.228, y));
        if (contrast > 172)
            role = Arrow::ZoomIn;
    }
    // Other hand, pencil and viewer tools in a known desktop application
    // get a fitted accent without claiming to know what the tool does.
    if (role == Arrow::None && desktopApp && ink >= .12 * a * d && ink < .89 * a * d && a <= w * .91 &&
        d <= h * .94 && std::min(a, d) >= 8)
        role = Arrow::Tool;
    if (role == Arrow::None)
        return {};
    // A private link cursor can only be accented. Put the same dot at its
    // actual click point without tracing a glove around the app's artwork.
    if (role == Arrow::Link)
        return {role};
    auto cutout = std::make_shared<vector<uint8_t>>(a * d);
    for (int y = 0; y < d; ++y)
        std::copy_n(&mask[(t + y) * w + l], a, cutout->begin() + y * a);
    // Centering convention matches (side - size)/2 in accent().
    return {role, a, d, l + (a + 1) / 2 - int(hot.x), t + (d + 1) / 2 - int(hot.y), std::move(cutout)};
}
namespace {
// Inspect only the cursor resource, never a desktop bitmap or an app window.
ArrowHint readGrip(HCURSOR cursor, bool desktopApp) {
    ICONINFO icon{};
    if (!GetIconInfo(cursor, &icon))
        return {};
    struct Cleanup {
        ICONINFO &i;
        HDC dc;
        ~Cleanup() {
            if (i.hbmColor)
                DeleteObject(i.hbmColor);
            if (i.hbmMask)
                DeleteObject(i.hbmMask);
            if (dc)
                DeleteDC(dc);
        }
    } cleanup{icon, CreateCompatibleDC(nullptr)};
    BITMAP meta{};
    if (!cleanup.dc || !GetObjectW(icon.hbmMask, sizeof(meta), &meta))
        return {};
    const int w = meta.bmWidth, h = icon.hbmColor ? meta.bmHeight : meta.bmHeight / 2;
    if (w < 12 || h < 12 || w > 256 || h > 256 || icon.xHotspot >= unsigned(w) ||
        icon.yHotspot >= unsigned(h))
        return {};
    vector<uint32_t> plane(size_t(w) * meta.bmHeight);
    const auto read = [&](HBITMAP source, int rows) {
        BITMAPINFO info{};
        auto &header = info.bmiHeader;
        header.biSize = sizeof header;
        header.biWidth = w;
        header.biHeight = -rows;
        header.biPlanes = 1;
        header.biBitCount = 32;
        header.biCompression = BI_RGB;
        return GetDIBits(cleanup.dc, source, 0, rows, plane.data(), &info, DIB_RGB_COLORS) == rows;
    };
    if (!read(icon.hbmMask, meta.bmHeight))
        return {};
    vector<uint8_t> mask(size_t(w) * h), tone(mask.size());
    for (size_t j = 0; j < mask.size(); ++j) {
        // For a monochrome pointer the lower plane can invert a pixel even
        // if its upper (AND) bit is set. Chromium splitters use this form.
        if (!icon.hbmColor)
            tone[j] = uint8_t(plane[j + mask.size()]);
        mask[j] = !(plane[j] & 255) || (!icon.hbmColor && (plane[j + mask.size()] & 255));
    }
    if (icon.hbmColor && read(icon.hbmColor, h)) {
        const bool transparent =
            std::any_of(plane.begin(), plane.end(), [](uint32_t p) { return p >> 24; });
        for (size_t j = 0; j < mask.size(); ++j) {
            const auto px = plane[j];
            if (transparent)
                mask[j] = (px >> 24) > 90;
            tone[j] = uint8_t(((px & 255) + 2 * ((px >> 8) & 255) + ((px >> 16) & 255)) / 4);
        }
    }
    return clientShape(mask, tone, w, h, {LONG(icon.xHotspot), LONG(icon.yHotspot)}, desktopApp);
}
} // namespace

ArrowHint clientCursor(HCURSOR cursor, bool desktopApp) {
    if (!cursor)
        return {};
    struct Cached {
        HCURSOR key = nullptr;
        ArrowHint hint;
        ULONGLONG refresh = 0;
        bool everyday = false;
    };
    // Zoom toggles between two handles. A drag alternates between an open
    // and a closed hand. Keep these changes inexpensive at high frame rates.
    static thread_local std::array<Cached, 6> entries;
    static thread_local size_t next = 0;
    const auto t = GetTickCount64();
    for (auto &v : entries)
        if (v.key == cursor && v.everyday == desktopApp && t < v.refresh)
            return v.hint;
    auto &slot = entries[next++ % entries.size()];
    slot = {cursor, readGrip(cursor, desktopApp), t + 1250, desktopApp};
    return slot.hint;
}

ArrowHint ArrowSensor::look(POINT p, bool titleBars, bool down, double t, bool desktopApp) {
    CURSORINFO info{sizeof(CURSORINFO)};
    if (!GetCursorInfo(&info) || info.flags != CURSOR_SHOWING || !info.hCursor) {
        reset();
        return {};
    }
    const bool start = down && !pressed;
    pressed = down;
    if (!down)
        held = Arrow::None;
    if (info.hCursor != LoadCursorW(nullptr, IDC_ARROW)) {
        // The named resize cursors change at the same instant the operating
        // system picks them. Never paint a second set of arrows over them.
        owner = nullptr;
        hit = Arrow::None;
        held = Arrow::None;
        if (Pointer::isOrdinary(info.hCursor))
            return {};
        DWORD ownerPid = 0;
        GetWindowThreadProcessId(WindowFromPoint(p), &ownerPid);
        if (ownerPid == GetCurrentProcessId())
            return {};
        auto hint = clientCursor(info.hCursor, desktopApp);
        // Some viewers reuse their open-hand resource while captured.
        // Keep the resource and its original hot spot, update just our mark.
        if (down && hint.shape == Arrow::Grab)
            hint.shape = Arrow::Grabbing;
        return hint;
    }
    if (down && !start) {
        // Captured drags may cross arbitrary edges and text. A file drag
        // that began in the client area must not become a window move.
        if (held != Arrow::None)
            return {held};
        GUITHREADINFO state{sizeof(GUITHREADINFO)};
        if (titleBars && GetGUIThreadInfo(0, &state) && (state.flags & GUI_INMOVESIZE) &&
            state.hwndMoveSize)
            return {Arrow::Move};
        return {};
    }
    // A borderless app may place a child window over the drag strip.
    // Only its root owns the nonclient frame.
    const HWND w = GetAncestor(WindowFromPoint(p), GA_ROOT);
    if (!w || !IsWindowVisible(w) || IsIconic(w)) {
        owner = nullptr;
        hit = Arrow::None;
        return {};
    }
    RECT r{};
    if (!GetWindowRect(w, &r))
        return {};
    const double k = std::max(1., GetDpiForWindow(w) / 96.);
    const bool band = p.y - r.top < (titleBars ? 88 : 16) * k;
    const bool edge = std::min({p.x - r.left, r.right - p.x, r.bottom - p.y}) < 16 * k;
    if (!band && !edge) {
        owner = nullptr;
        hit = Arrow::None;
        return {};
    }
    // Ask only for the window frame's hit code. Bound the work when a
    // window is unresponsive. Never ask for titles or client data.
    if (w != owner) {
        owner = w;
        hit = Arrow::None;
        when = retry = -1;
    }
    if (t >= retry &&
        (start || t - when >= .12 || (t - when >= .012 && (sampled.x != p.x || sampled.y != p.y)))) {
        DWORD_PTR answer{};
        const bool ok =
            SendMessageTimeoutW(w, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y),
                                SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 4, &answer) != 0;
        hit = ok ? hitArrow(LRESULT(answer), titleBars) : Arrow::None;
        sampled = p;
        when = t;
        retry = ok ? t : t + .75;
    }
    if (!titleBars && hit == Arrow::Move)
        hit = Arrow::None;
    if (start)
        held = hit;
    return {hit};
}
} // namespace win
