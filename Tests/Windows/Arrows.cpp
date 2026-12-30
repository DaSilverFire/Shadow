// Exercise the exact cursor rasters, hit roles and real cursor bitmap decoder.
// Never set a system cursor, inspect a real window, move the mouse or open a UI.
#include "Pointer.hpp"
#include <fstream>
#include <filesystem>
#include <set>
#include <stdexcept>
using namespace win;
namespace {
int checks;
void test(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
    ++checks;
}
const auto roles = std::array{32644u, 32645u, 32642u, 32643u, 32646u};
const auto arrows =
    std::array{Arrow::Horizontal, Arrow::Vertical, Arrow::Falling, Arrow::Rising, Arrow::Move};
void mapping() {
    for (size_t i = 0; i < roles.size(); ++i)
        test(standardArrow(roles[i]) == arrows[i], "system role");
    for (auto i : {32512, 32513, 0, 32647})
        test(standardArrow(i) == Arrow::None, "preserve unrelated cursor");
    for (int n : {HTLEFT, HTRIGHT})
        test(hitArrow(n, true) == Arrow::Horizontal, "side");
    for (int n : {HTTOP, HTBOTTOM})
        test(hitArrow(n, true) == Arrow::Vertical, "top/bottom");
    for (int n : {HTTOPLEFT, HTBOTTOMRIGHT, HTGROWBOX})
        test(hitArrow(n, true) == Arrow::Falling, "descending diagonal");
    for (int n : {HTTOPRIGHT, HTBOTTOMLEFT})
        test(hitArrow(n, true) == Arrow::Rising, "ascending diagonal");
    test(hitArrow(HTCAPTION, true) == Arrow::Move && hitArrow(HTCAPTION, false) == Arrow::None,
         "caption opt-out");
    for (int n : {HTCLIENT, HTCLOSE, HTMINBUTTON, HTMAXBUTTON, HTSYSMENU, HTMENU, HTNOWHERE,
                  HTTRANSPARENT, HTVSCROLL})
        test(hitArrow(n, true) == Arrow::None, "ordinary window controls");
}
int alpha(const vector<uint8_t> &p, int side, int x, int y) {
    return p[4 * size_t(y * side + x) + 3];
}
void grip() {
    for (int side : {32, 40, 48, 64, 96, 128, 192, 256}) {
        for (const auto &palette : tipColors) {
            DotStyle style;
            style.apply(palette);
            const auto spread = arrowPixels(side, Arrow::Grab, style);
            const auto curled = arrowPixels(side, Arrow::Grabbing, style);
            auto mass = [&](const auto &image) {
                double sum = 0;
                for (int i = 0; i < side; ++i)
                    test(!alpha(image, side, i, 0) && !alpha(image, side, i, side - 1) &&
                             !alpha(image, side, 0, i) && !alpha(image, side, side - 1, i),
                         "paw margin");
                for (size_t i = 3; i < image.size(); i += 4)
                    sum += image[i];
                test(alpha(image, side, side / 2, side / 2) == 255, "the paw covers the click");
                return sum / (side * side * 255.);
            };
            double open = mass(spread), closed = mass(curled);
            test(open > .49 && open < .59 && closed > .39 && closed < .47 && closed / open > .75 &&
                     closed / open < .83,
                 "four spread toes curl inward");
        }
    }
}
// For an unscaled handle the requested center must survive exactly.
// At a different DPI Windows can resample an even bitmap to an odd width
// and round its center up, e.g. 84 at 168 DPI becomes 27 with hotspot 14.
// Permit only that half-pixel quantization on a resized readback.
bool centeredTool(int requested, bool sameDpi, LONG width, LONG height, DWORD x, DWORD y) {
    if (width <= 0 || width != height || x != y || x >= DWORD(width))
        return false;
    if (width == requested)
        return x == DWORD(requested / 2);
    return !sameDpi && std::abs(2LL * x - width) <= 1;
}
void toolHotspots() {
    using SystemDpi = UINT(WINAPI *)();
    const auto current = reinterpret_cast<SystemDpi>(
        reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem")));
    const UINT system = current ? current() : 96u;
    test(centeredTool(48, true, 48, 48, 24, 24) && centeredTool(84, false, 27, 27, 14, 14) &&
             centeredTool(120, false, 19, 19, 10, 10) && centeredTool(84, false, 27, 27, 13, 13),
         "exact and nearest-half scaled hardware centers");
    test(!centeredTool(84, true, 27, 27, 14, 14) && !centeredTool(84, false, 27, 27, 14, 13) &&
             !centeredTool(84, false, 27, 27, 15, 15) && !centeredTool(84, false, 28, 28, 15, 15) &&
             !centeredTool(84, false, 84, 84, 43, 43) && !centeredTool(48, true, 48, 48, 23, 23) &&
             !centeredTool(84, false, 27, 28, 14, 14),
         "reject actual offset, changed same-DPI size and nonsquare readbacks");
    for (const UINT dpi : {96, 120, 144, 168, 192, 240, 288, 384}) {
        for (auto role : {Arrow::Dot, Arrow::Link, Arrow::Grab, Arrow::Grabbing, Arrow::Working,
                          Arrow::Precision, Arrow::Cell, Arrow::ZoomIn, Arrow::ZoomOut, Arrow::Help,
                          Arrow::Copy, Arrow::Alias, Arrow::Menu, Arrow::Unavailable, Arrow::Remove}) {
            const int requested = std::min(256, (Pointer::cursorSide(dpi) * 48 + 16) / 32);
            const auto raster = toolPixels(requested, requested / 48., role, {});
            test(raster.size() == size_t(requested) * requested * 4, "complete tool raster");
            const auto cursor = Pointer::tool(dpi, role, {});
            ICONINFO info{};
            const bool inspected = cursor && GetIconInfo(cursor, &info);
            BITMAP bitmap{};
            const bool read =
                inspected && info.hbmColor && GetObjectW(info.hbmColor, sizeof bitmap, &bitmap);
            if (info.hbmMask)
                DeleteObject(info.hbmMask);
            if (info.hbmColor)
                DeleteObject(info.hbmColor);
            if (cursor)
                DestroyCursor(cursor);
            if (role == Arrow::Dot)
                std::printf("DPI %u on %u, requested %d, observed %ld x %ld, hotspot %lu,%lu\n",
                            dpi, system, requested, bitmap.bmWidth, bitmap.bmHeight, info.xHotspot, info.yHotspot);
            test(read && !info.fIcon && centeredTool(requested, dpi == system, bitmap.bmWidth,
                                                    bitmap.bmHeight, info.xHotspot, info.yHotspot),
                 "actual cursor bitmap is centred at the hardware hotspot");
        }
        const int side = int(44 * dpi / 96);
        const int width = int(18 * dpi / 96);
        const auto outline = std::make_shared<vector<uint8_t>>(width * width, 255);
        const ArrowHint a{Arrow::Grab, width, width, -2, 1, outline};
        const ArrowHint b{Arrow::Grabbing, width, width, -2, 1, outline};
        const auto first = hintPixels(side, a, a.unit(1), {}),
                   second = hintPixels(side, b, b.unit(1), {});
        int visible = 0;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const auto k = 4 * (y * side + x);
                if (x >= (side + width) / 2 || y >= (side + width) / 2)
                    visible += std::abs(int(first[k + 3]) - second[k + 3]) > 32;
            }
        test(visible > 12 && a.dx == b.dx && a.dy == b.dy && a.outline == b.outline,
             "private hand remains at the same offset with a visible grip outside its silhouette");
    }
}
void themeRoles() {
    const DWORD all[]{32512, 32513, 32514, 32515, 32516, 32642, 32643, 32644, 32645, 32646,
                      32648, 32649, 32650, 32651, 32671, 32672};
    int pictures = 0;
    for (int n = 0; n < int(std::size(PointerTheme::choices)); ++n) {
        const auto &palette = PointerTheme::choices[n];
        vector<uint8_t> last;
        for (int step = 8; step <= 14; ++step) {
            const auto s = PointerTheme{true, n, double(step)}.style();
            test(s.theme == n && s.outer == palette.rim && s.outline == palette.ink &&
                     s.inner == palette.core && !s.decor.animated(), "complete cursor palette");
            for (int side : {40, 50, 60, 80, 120, 256}) {
                std::set<vector<uint8_t>> unique;
                for (DWORD role : all) {
                    const auto p = Pointer::forRole(role, side, s);
                    const auto h = Pointer::hotspot(role, side, s);
                    test(p.size() == size_t(side * side * 4) && h.x >= 0 && h.x < side && h.y >= 0 &&
                             h.y < side, "valid theme size and hotspot");
                    test(unique.insert(p).second, "every themed role has a distinct glyph");
                    if (role == 32512 || role == 32649) {
                        test(alpha(p, side, h.x, h.y) > 0 && h.y < side / 5,
                             "hit point lies at the arrow tip or index finger");
                        bool clear = true;
                        for (int i = 0; i < side; ++i)
                            clear &= !alpha(p, side, i, 0) && !alpha(p, side, i, side - 1) &&
                                     !alpha(p, side, 0, i) && !alpha(p, side, side - 1, i);
                        test(clear, "arrow and link have unclipped rims");
                    } else {
                        test(h.x == side / 2 && h.y == side / 2, "centered tool hotspot");
                    }
                    if (role == 32512 && side == 40) {
                        test(p != last, "each pointer size changes the arrow");
                        last = p;
                    }
                    if (role == 32513)
                        test(Pointer::forRole(role, side, s, true, TextMouse::Phase::Hidden) == p &&
                                 Pointer::forRole(role, side, s, false, TextMouse::Phase::Hover) == p,
                             "cursor-only I-beam survives old typing and wheel states");
                    ++pictures;
                }
            }
        }
    }
    std::printf("PASS %d theme rasters, six palettes, seven sizes, six scales, 16 pointer roles\n", pictures);
}
void rolesAndColors() {
    using Phase = TextMouse::Phase;
    for (int side : {32, 36, 40, 48, 56, 64, 72, 80, 96, 128, 160, 192, 256}) {
        for (bool open : {false, true}) {
            for (double length : {20., 24., 28.}) {
                DotStyle s;
                s.arrows = {length, open, true};
                s.inner = 0x42d7ab;
                s.text.kind = TextPointer::Beam;
                const int hot = side / 2;
                const auto normal = Pointer::picture(side, s);
                test(Pointer::forRole(32512, side, s) == normal, "normal pointer unchanged");
                test(Pointer::forRole(32513, side, s, false, Phase::Hover) ==
                         Pointer::picture(side, s, false, Phase::Hover),
                     "text cursor unchanged");
                for (size_t i = 0; i < roles.size(); ++i) {
                    auto pixels = Pointer::forRole(roles[i], side, s);
                    test(pixels != normal, "resize arrow must not be the standard dot");
                    test(pixels == Pointer::forRole(roles[i], side, s, true, Phase::Hidden),
                         "a stale typing frame cannot hide resize arrows");
                    test(pixels == Pointer::forRole(roles[i], side, s, false, Phase::Selecting),
                         "a selection cannot shrink a resize arrow");
                    const auto center = size_t(hot * side + hot) * 4;
                    test(pixels[center] == 0xab && pixels[center + 1] == 0xd7 &&
                             pixels[center + 2] == 0x42 && pixels[center + 3] == 255,
                         "hot point and exact dye");
                    int l = side, t = side, r = 0, b = 0;
                    double xx = 0, yy = 0, xy = 0;
                    bool symmetric = true;
                    for (int y = 0; y < side; ++y)
                        for (int x = 0; x < side; ++x) {
                            int a = alpha(pixels, side, x, y);
                            if (!a)
                                continue;
                            l = std::min(l, x);
                            r = std::max(r, x);
                            t = std::min(t, y);
                            b = std::max(b, y);
                            const double u = x - hot, v = y - hot;
                            xx += a * u * u;
                            yy += a * v * v;
                            xy += a * u * v;
                            if (!x || !y || std::abs(alpha(pixels, side, side - x, side - y) - a) > 1)
                                symmetric = false;
                        }
                    test(symmetric && l + r == 2 * hot && t + b == 2 * hot,
                         "balanced around the click point");
                    test(l > 0 && r < side - 1 && t > 0 && b < side - 1,
                         "transparent padding on all sides");
                    test(i == 0   ? xx > 2 * yy
                         : i == 1 ? yy > 2 * xx
                         : i == 2 ? xy > .2 * xx
                         : i == 3 ? xy < -.2 * xx
                                  : std::abs(xx - yy) < 1.,
                         "horizontal, vertical, diagonal and move orientation");
                    if (side <= 96) {
                        const uint8_t blank[]{0, 0, 0, 0};
                        auto worn = Pointer::together(blank, 4, {1, 1}, {0, 0}, pixels, side);
                        const int at = int(worn.hot.y) * worn.side + int(worn.hot.x);
                        test(worn.pixels[size_t(at) * 4 + 3] == 255 &&
                                 worn.pixels[size_t(at) * 4] == 0xab,
                             "hot spot survives the shell path");
                        bool equal = true;
                        for (int v = -hot; v < hot; ++v)
                            for (int u = -hot; u < hot; ++u)
                                if (alpha(worn.pixels, worn.side, worn.hot.x + u, worn.hot.y + v) !=
                                    alpha(pixels, side, hot + u, hot + v))
                                    equal = false;
                        test(equal, "whole arrow survives the shell path");
                    }
                }
            }
        }
    }
}
void clickable() {
    // A link is a change of state of the dot. A press must still land on
    // the same pixel, even after a text field, style or display change.
    for (int side : {32, 33, 36, 40, 48, 56, 64, 72, 80, 96, 128, 160, 192, 256})
        for (double diameter : {7., 9., 13.5, 18.})
            for (bool custom : {false, true}) {
                DotStyle style;
                style.diameter = diameter;
                style.innerPercent = custom ? 90 : 55;
                if (custom) {
                    style.inner = 0x84dfff;
                    style.outline = 0x13122a;
                    style.outer = 0xffecd5;
                }
                const auto dot = Pointer::forRole(32512, side, style);
                const auto link = Pointer::forRole(32649, side, style);
                test(dot == Pointer::picture(side, style), "ordinary dot unchanged");
                test(link.size() == dot.size(), "link keeps the cursor canvas");
                bool intact = true, clear = true;
                int lit = 0;
                const int mid = side / 2;
                for (int y = 0; y < side; ++y)
                    for (int x = 0; x < side; ++x) {
                        const auto k = 4 * size_t(y * side + x);
                        if (dot[k + 3])
                            intact &= std::equal(dot.begin() + k, dot.begin() + k + 4, link.begin() + k);
                        else if (link[k + 3] > 150)
                            ++lit;
                        if (link[k + 3] &&
                            (x == 0 || y == 0 || x == side - 1 || y == side - 1 ||
                             (std::hypot(x - mid, y - mid) > (style.radius() + 7.4) * side / 32. + .75 &&
                              std::hypot(x - mid - (style.radius() + 4.25) * .88 * side / 32.,
                                         y - mid + ((style.radius() + 4.25) * .88 + 1.6) * side / 32.) >
                                  3.7 * side / 32. + .75)))
                            clear = false;
                    }
                test(intact, "link hover preserves every visible dot pixel and its hot spot");
                test(lit >= 10 * side * side / 1024, "separate visible click cue");
                test(clear, "small hover cue fits without touching canvas edges");
                test(Pointer::forRole(32649, side, style, true, TextMouse::Phase::Hidden) == link,
                     "leaving a text field restores the full clickable dot");
                test(arrowPixels(side, Arrow::Link, style) == link, "preview and system hand match");
                const uint8_t blank[] = {0, 0, 0, 0};
                auto worn = Pointer::together(blank, 4, {1, 1}, {0, 0}, link, side);
                const auto center = 4 * size_t(worn.hot.y * worn.side + worn.hot.x);
                test(std::equal(dot.data() + 4 * (mid * side + mid), dot.data() + 4 * (mid * side + mid) + 4,
                                worn.pixels.data() + center), "menu composition keeps the dot centred");
            }
}
void tools() {
    constexpr DWORD ids[]{32514, 32515, 32516, 32648, 32649, 32650, 32651, 32671, 32672};
    constexpr Arrow kinds[]{Arrow::Wait,        Arrow::Precision, Arrow::Up,
                            Arrow::Unavailable, Arrow::Link,      Arrow::Working,
                            Arrow::Help,        Arrow::Location,  Arrow::Person};
    for (int size : {32, 40, 48, 64, 96, 128, 192, 256}) {
        vector<vector<uint8_t>> seen;
        for (size_t n = 0; n < std::size(ids); ++n) {
            const auto id = ids[n];
            DotStyle s;
            s.inner = 0x52f14a;
            test(standardArrow(id) == kinds[n], "system tool role");
            auto colour = Pointer::forRole(id, size, s);
            test(colour != Pointer::picture(size, s) && colour != Pointer::forRole(id, size, {}),
                 "themed tool");
            test(std::find(seen.begin(), seen.end(), colour) == seen.end(), "unique action");
            test(colour == Pointer::forRole(id, size, s, true, TextMouse::Phase::Hidden),
                 "keep the tool while typing");
            test(alpha(colour, size, size / 2, size / 2) > 245, "hot point is visible");
            bool margins = true;
            for (int i = 0; i < size; ++i)
                if (alpha(colour, size, 0, i) || alpha(colour, size, size - 1, i) ||
                    alpha(colour, size, i, 0) || alpha(colour, size, i, size - 1))
                    margins = false;
            test(margins, "full symbol fits at this DPI");
            seen.push_back(std::move(colour));
        }
    }
    vector<uint8_t> blank(1024), mark(1024), solid(1024, 1);
    for (int i = 0; i < 32; i++)
        mark[16 * 32 + i] = mark[i * 32 + 16] = 1;
    for (bool known : {false, true}) {
        for (auto m : {blank, mark, solid})
            test(clientShape(m, {}, 32, 32, {16, 16}, known).shape == Arrow::None,
                 "ignore blank, reticle or block");
        test(clientShape(mark, {}, 256, 256, {0, 0}, known).shape == Arrow::None, "short mask");
    }
    // A light circular lens on a diagonal stem. Plus and minus share an
    // outline. Exercise both on white and dark with a non-centred hot spot.
    for (int k : {1, 2, 3, 4})
        for (bool plus : {true, false})
            for (bool light : {true, false}) {
                const int size = 32 * k;
                vector<uint8_t> m(size * size), tone(m.size());
                for (int j = 0; j < size; ++j)
                    for (int i = 0; i < size; ++i) {
                        const int x = i / k - 4, y = j / k - 7;
                        const bool lens = std::hypot(x - 5.5, y - 5.5) < 6.05;
                        bool stem = x >= 9 && y >= 9 && std::abs(x - y) <= 1 && x + y <= 29;
                        bool line = ((y == 5 || y == 6) && x >= 3 && x <= 8) ||
                                    (plus && (x == 5 || x == 6) && y >= 3 && y <= 8);
                        m[j * size + i] = lens || stem;
                        tone[j * size + i] = (line != light) ? 255 : 0;
                    }
                auto hint = clientShape(m, tone, size, size, {10 * k, 13 * k});
                test(hint.shape == (plus ? Arrow::ZoomIn : Arrow::ZoomOut), "zoom lens and polarity");
                test(hint.dx == 2 * k && hint.dy == 2 * k, "lens centered relative to click");
                auto layer = hintPixels(44 * k, hint, hint.unit(1.), {});
                test(alpha(layer, 44 * k, 22 * k, 22 * k) > 0, "lens accent raster");
            }
}
void splitters() {
    // Two bars between opposing arrows. Construct the monochrome cursor
    // privately, in both transparent/black and inverting forms.
    for (bool row : {false, true})
        for (bool invert : {false, true})
            for (int k : {1, 2, 3, 4}) {
                const int size = 32 * k;
                vector<uint8_t> andMask(size * size / 8, 255), xorMask(size * size / 8, 0);
                for (int y = 0; y < size; ++y)
                    for (int x = 0; x < size; ++x) {
                        const int a = std::abs((row ? y : x) / k - 13),
                                  b = std::abs((row ? x : y) / k - 11);
                        if ((a == 2 && b <= 8) ||
                            (a >= 4 && a <= 10 && (b == 0 || (a + b == 10 && b <= 3)))) {
                            auto idx = size_t(y * size + x) / 8;
                            auto bit = uint8_t(128u >> (x % 8));
                            if (invert)
                                xorMask[idx] |= bit;
                            else
                                andMask[idx] &= ~bit;
                        }
                    }
                HCURSOR cursor =
                    CreateCursor(GetModuleHandleW(nullptr), (row ? 11 : 13) * k, (row ? 13 : 11) * k,
                                 size, size, andMask.data(), xorMask.data());
                test(cursor != nullptr, "make private divider cursor");
                const auto hint = clientCursor(cursor);
                DestroyCursor(cursor);
                test(hint.shape == (row ? Arrow::Row : Arrow::Column), "split cursor shape");
                test(std::abs(hint.dx) <= k && std::abs(hint.dy) <= k,
                     "private hotspot relative to ink");
                const auto pixels = hintPixels(44 * k, hint, k, {});
                test(alpha(pixels, 44 * k, 22 * k, 22 * k) > 200, "visible divider backing");
            }
    vector<uint8_t> m(32 * 32);
    for (int i = 0; i < 32; ++i)
        m[16 * 32 + i] = m[i * 32 + 16] = 1;
    test(!dividerShape(m, 32, 32, {16, 16}).split(), "crosshair is not a split handle");
    for (int i = 0; i < 32; ++i)
        m[i * 32 + 16] = 0;
    test(!dividerShape(m, 32, 32, {16, 16}).split(), "text or line is not a split handle");
    test(!dividerShape({}, 32, 32, {16, 16}).split(), "empty pointer");
}
void fixture(const wchar_t *path, Arrow expected) {
    for (int size : {32, 40, 48, 64, 96}) {
        HCURSOR c = HCURSOR(LoadImageW(nullptr, path, IMAGE_CURSOR, size, size, LR_LOADFROMFILE));
        test(bool(c), "open the cursor sample");
        auto hint = clientCursor(c);
        DestroyCursor(c);
        std::printf("Sample %d role %d, glyph %d by %d, center offset %d %d\n", size, int(hint.shape),
                    hint.wide, hint.high, hint.dx, hint.dy);
        test(hint.shape == expected, "recognize the application splitter");
    }
}
// Optional private test resources from the browsers' public resource trees.
// No application, document or desktop cursor is opened to exercise them.
void viewers(const wstring &dir) {
    using A = Arrow;
    const std::pair<const wchar_t *, A> samples[] = {{L"ref/zoom_in", A::ZoomIn},
                                                     {L"ref/zoom_out", A::ZoomOut},
                                                     {L"ref/hand_grab", A::Grab},
                                                     {L"ref/hand_grabbing", A::Grabbing},
                                                     {L"ref/copy", A::Copy},
                                                     {L"ref/aliasb", A::Alias},
                                                     {L"ref/col_resize", A::Column},
                                                     {L"ref/row_resize", A::Row},
                                                     {L"ref/vertical_text", A::VerticalText},
                                                     {L"ref/cell", A::Cell},
                                                     {L"ref/pan_middle", A::Pan},
                                                     {L"ref/pan_north_east", A::Pan},
                                                     {L"other/zoom_in", A::ZoomIn},
                                                     {L"other/zoom_out", A::ZoomOut},
                                                     {L"other/grab", A::Grab},
                                                     {L"other/grabbing", A::Grabbing},
                                                     {L"other/copy", A::Copy},
                                                     {L"other/aliasb", A::Alias},
                                                     {L"other/col_resize", A::Column},
                                                     {L"other/row_resize", A::Row},
                                                     {L"other/vertical_text", A::VerticalText},
                                                     {L"other/cell", A::Cell},
                                                     {L"other/select", A::Link},
                                                     {L"other/none", A::None},
                                                     {L"ref/pan_middle_horizontal", A::Pan},
                                                     {L"ref/pan_middle_vertical", A::Pan},
                                                     {L"ref/pan_east", A::Pan},
                                                     {L"ref/pan_north", A::Pan},
                                                     {L"ref/pan_north_west", A::Pan},
                                                     {L"ref/pan_west", A::Pan},
                                                     {L"ref/pan_south_west", A::Pan},
                                                     {L"ref/pan_south", A::Pan},
                                                     {L"ref/pan_south_east", A::Pan}};
    int tested = 0, misses = 0;
    for (auto [name, kind] : samples)
        for (int side : {32, 36, 40, 48, 56, 64, 72, 80, 96, 128}) {
            const auto file = dir + L"/" + name + L".cur";
            auto cursor =
                HCURSOR(LoadImageW(nullptr, file.c_str(), IMAGE_CURSOR, side, side, LR_LOADFROMFILE));
            test(cursor != nullptr, "load viewer cursor");
            auto hint = clientCursor(cursor, true);
            const bool viewer =
                kind == A::ZoomIn || kind == A::ZoomOut || kind == A::Grab || kind == A::Grabbing;
            const auto strict = viewer ? clientCursor(cursor).shape : kind;
            if (hint.shape != kind || strict != kind) {
                std::printf("Cursor %s at %d expected %d got %d (strict %d, %d by %d, offsets %d %d)\n",
                            narrow(name).c_str(), side, int(kind), int(hint.shape), int(strict),
                            hint.wide, hint.high, hint.dx, hint.dy);
                ++misses;
                DestroyCursor(cursor);
                continue;
            }
            test(hint.shape == kind, "recognise client role");
            if (kind == A::Link) {
                test(!hint.outline && hint.dx == 0 && hint.dy == 0, "no private link glove or offset");
                test(hintPixels(side, hint, hint.unit(side / 32.), {}) == Pointer::forRole(32649, side, {}),
                     "private link uses the system hover dot at its tip");
            }
            if (viewer)
                test(strict == kind, "viewer tool independent of process name");
            DestroyCursor(cursor);
            if (kind == A::None)
                continue;
            const auto unit = hint.unit(side / 32.);
            const int n = 2 * int(std::ceil(22 * unit));
            auto accent = hintPixels(n, hint, unit, {});
            test(accent.size() == size_t(n * n * 4) && alpha(accent, n, 0, 0) == 0 &&
                     alpha(accent, n, n - 1, n - 1) == 0,
                 "padded cursor accent");
            if (hint.outline) {
                // Some of the accent must be visible AFTER the original cursor
                // covers the glyph. Also check the outline stays clear of tile edges.
                int visible = 0;
                for (int j = 0; j < n; ++j)
                    for (int i = 0; i < n; ++i) {
                        if (alpha(accent, n, i, j) < 190)
                            continue;
                        const int x = i - (n - hint.wide) / 2, y = j - (n - hint.high) / 2;
                        if (x < 0 || x >= hint.wide || y < 0 || y >= hint.high ||
                            !(*hint.outline)[y * hint.wide + x])
                            ++visible;
                    }
                test(visible >= int(12 * unit * unit),
                     "visible themed surround after hardware cursor composition");
            }
            ++tested;
        }
    test(misses == 0, "all viewer tool roles at all scales");
    std::printf("Viewer resources passed at 10 scales, %d visible and 10 invisible\n", tested);
}
// Same order and logical field of view as the approved cross-platform
// sheet. Export straight BGRA only in this explicit, isolated test mode.
void samples(const wchar_t *file) {
    std::ofstream out(std::filesystem::path(file), std::ios::binary);
    constexpr int side = 288;
    constexpr double k = 6;
    int count = 0;
    auto emit = [&](const vector<uint8_t> &bits) {
        test(bits.size() == side * side * 4, "complete sample");
        out.write(reinterpret_cast<const char *>(bits.data()), bits.size());
        ++count;
    };
    DotStyle s;
    // Compare the smaller reading dots at a common pixel boundary. The
    // hardware hotspot is always the center of a pixel, while a Mac point
    // lies on a pixel boundary at an even backing size. Integrate 2x2
    // coverage at an odd half-pixel offset for the cross-platform sheet.
    auto tip = [&](double scale) {
        const auto high = tipPixels(s, side * 2, scale * 2);
        vector<uint8_t> data(side * side * 4);
        for (int y = 1; y < side - 1; ++y)
            for (int x = 1; x < side - 1; ++x) {
                int sums[4]{};
                for (int j = 0; j < 3; ++j)
                    for (int i = 0; i < 3; ++i) {
                        const auto *p = high.data() + 4 * ((y * 2 + j) * side * 2 + x * 2 + i);
                        const int weight = (j == 1 ? 2 : 1) * (i == 1 ? 2 : 1);
                        for (int c = 0; c < 3; ++c)
                            sums[c] += p[c] * p[3] * weight;
                        sums[3] += p[3] * weight;
                    }
                auto *pixel = data.data() + 4 * (y * side + x);
                if (sums[3])
                    for (int c = 0; c < 3; ++c)
                        pixel[c] = uint8_t((sums[c] + sums[3] / 2) / sums[3]);
                pixel[3] = uint8_t((sums[3] + 8) / 16);
            }
        emit(data);
    };
    tip(k);
    for (auto a : {Arrow::Link, Arrow::Grab, Arrow::Grabbing, Arrow::Working, Arrow::Precision,
                   Arrow::Cell, Arrow::ZoomIn, Arrow::ZoomOut, Arrow::Help, Arrow::Copy, Arrow::Alias,
                   Arrow::Menu, Arrow::Unavailable, Arrow::Remove})
        emit(toolPixels(side, k, a, s));
    tip(k * s.textScale(false));
    for (auto kind : {TextPointer::Beam, TextPointer::Slim, TextPointer::Split, TextPointer::Ring}) {
        s.text.kind = kind;
        emit(writingPixels(side, k, s, false));
    }
    for (bool open : {false, true}) {
        s.arrows.open = open;
        for (auto a : arrows)
            emit(handlePixels(side, k, a, s));
    }
    tip(k * s.textScale(true));
    out.close();
    test(count == 31 && bool(out), "31 sample renders written");
    std::puts("PASS 31 hardware cursor renders, 48 logical points at 6x.");
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    try {
        if (argc == 3 && wstring(argv[1]) == L"--samples") {
            samples(argv[2]);
            return 0;
        }
        mapping();
        grip();
        toolHotspots();
        themeRoles();
        rolesAndColors();
        std::puts("Five role mappings, 13 sizes, both styles, three lengths, dye, selection and "
                  "composition passed");
        clickable();
        tools();
        splitters();
        std::puts("Color-independent split controls and negative checks passed");
        if (argc == 3 && wstring(argv[1]) == L"--viewers")
            viewers(argv[2]);
        else if (argc == 3) {
            fixture(argv[1], Arrow::Column);
            fixture(argv[2], Arrow::Row);
        }
        std::printf("PASS %d cursor checks\n", checks);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL after %d: %s\n", checks, e.what());
        return 1;
    }
}
