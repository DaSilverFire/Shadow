#include "Expressions.hpp"

namespace win {
bool InkLine::valid() const {
    if (color < 0 || color > 0xffffff || !(width >= .005 && width <= .5) ||
        !(opacity >= 0 && opacity <= 1) || points.empty() || points.size() > FaceFrame::pointLimit)
        return false;
    return std::all_of(points.begin(), points.end(), [](auto p) {
        return p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1;
    });
}
InkLine InkLine::reflected() const {
    auto copy = *this;
    for (auto &p : copy.points) p.x = 1. - p.x;
    return copy;
}
size_t FaceFrame::points() const {
    size_t n = 0;
    for (const auto &line : lines()) n += line.points.size();
    return n;
}
bool FaceFrame::valid() const {
    if (track < SCExpressionSleep || track >= SCClipCount || ticks < 1 || ticks > 100 ||
        lines().size() > lineLimit || points() > pointLimit) return false;
    return std::all_of(lines().begin(), lines().end(), [](const auto &line) { return line.valid(); });
}
bool FaceFrame::raster(int channel, vector<uint8_t> &rgba) const {
    if (channel < 0 || channel >= FaceArt::Count || !valid()) return false;
    const Size size = FaceArt::dimensions[channel];
    vector<SCInkPoint> path;
    vector<SCInkStroke> strokes;
    path.reserve(points());
    strokes.reserve(lines().size());
    for (const auto &stroke : lines()) {
        strokes.push_back({int(path.size()), int(stroke.points.size()), stroke.color, stroke.erase,
                           float(stroke.width), float(stroke.opacity)});
        for (auto p : stroke.points) path.push_back({float(p.x), float(p.y)});
    }
    rgba.resize(size_t(size.wide) * size.high * 4);
    return sc_face_ink_raster(path.data(), int(path.size()), strokes.data(), int(strokes.size()), size.wide,
                              size.high, rgba.data(), int(rgba.size())) == 1;
}
uint32_t FaceArt::active() const {
    uint32_t mask = 0;
    for (int i = 0; i < Count; ++i) if (kind(i)) mask |= 1u << i;
    return mask;
}
uint32_t FaceArt::ink() const {
    uint32_t mask = 0;
    for (int i = 0; i < Count; ++i) if (kind(i) == -1) mask |= 1u << i;
    return mask;
}
size_t FaceArt::points() const {
    size_t total = 0;
    for (const auto &channel : frames) for (const auto &frame : channel) total += frame.points();
    return total;
}
bool FaceArt::valid() const {
    for (auto color : tints)
        if (color && (*color < 0 || *color > 0xffffff)) return false;
    size_t total = 0;
    for (int i = 0; i < Count; ++i) {
        if (kind(i) < -1 || kind(i) > 3 || frames[i].size() > frameLimit) return false;
        bool neutral = false;
        for (const auto &frame : frames[i]) {
            if (!frame.valid()) return false;
            if (frame.track == SCExpressionNeutral) neutral = true;
            total += frame.points();
            if (total > totalLimit) return false;
        }
        if ((kind(i) == -1 || !frames[i].empty()) && !neutral) return false;
    }
    return true;
}
SCFaceParts FaceArt::native(SCCreatorFace sculpt, int iris, int otherIris, int nose) const {
    return {kind(Eyes), kind(Nose), kind(Mouth), tints[Iris].value_or(iris), tints[OtherIris].value_or(otherIris),
            tints[NoseTint].value_or(nose), tints[MouthTint].value_or(-1), sculpt};
}
FaceFrame FaceArt::starter(int channel, bool light) {
    FaceFrame f;
    FaceFrame::Lines strokes;
    if (channel == Eyes) {
        // The upper rim is also the automatic blink. Give Shadow a gold
        // rim so the closed lid remains visible on a black coat.
        strokes = {{light ? 0xffd788 : 0x181321, .5, 1, false, {{.25, .40}, {.25, .58}}},
                   {0xffcc56, .415, 1, false, {{.25, .42}, {.25, .58}}},
                   {0x181321, .296, 1, false, {{.25, .407}, {.25, .51}}},
                   {0xfff8e8, .106, 1, false, {{.215, .31}}}};
        for (int i = 0; i < 3; ++i) strokes.push_back(strokes[i].reflected());
        strokes.push_back({0xfff8e8, .106, 1, false, {{.715, .31}}});
    } else if (channel == Nose) {
        strokes = {{0xb24c5f, .34, 1, false, {{.32, .396}, {.68, .396}, {.5, .666}, {.32, .396}}},
                   {0xffcbb0, .073, 1, false, {{.365, .34}, {.45, .34}}}};
    } else if (channel == Mouth) {
        strokes.push_back({light ? 0xffd9ae : 0x722338, .1, 1, false,
                           {{.5, .38}, {.46, .50}, {.39, .57}, {.33, .565}, {.27, .50}}});
        strokes.push_back(strokes[0].reflected());
    }
    f.replace(std::move(strokes));
    return f;
}
} // namespace win
