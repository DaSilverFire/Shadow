#pragma once
#include "Base.hpp"
#include <optional>

namespace win {
// Stroke positions and widths remain doubles from input to export. Only
// the rasterizer consumes floats. All points are local to one feature.
struct InkPoint {
    double x = 0, y = 0;
    bool operator==(const InkPoint &) const = default;
};
struct InkLine {
    int color = 0;
    double width = .065, opacity = 1;
    bool erase = false;
    vector<InkPoint> points;
    bool operator==(const InkLine &) const = default;
    InkLine reflected() const;
    bool valid() const;
};
struct FaceFrame {
    static constexpr size_t lineLimit = 256, pointLimit = 8192;
    int track = SCExpressionNeutral, ticks = 10;
    // Copying or reordering a frame doesn't copy the strokes. Undo, the
    // live view and the thumbnail can all share a finished drawing.
    using Lines = vector<InkLine>;
    using Paper = std::shared_ptr<const Lines>;
    Paper drawing;
    const Lines &lines() const {
        static const Lines none;
        return drawing ? *drawing : none;
    }
    void replace(Lines lines) { drawing = lines.empty() ? Paper() : std::make_shared<const Lines>(std::move(lines)); }
    bool operator==(const FaceFrame &b) const {
        return track == b.track && ticks == b.ticks && (drawing == b.drawing || lines() == b.lines());
    }
    size_t points() const;
    bool valid() const;
    SCExpressionKey key() const { return {track, ticks}; }
    bool raster(int channel, vector<uint8_t> &rgba) const;
};
struct FaceArt {
    enum Channel { Eyes, Nose, Mouth, Count };
    enum Color { Iris, OtherIris, NoseTint, MouthTint, Colors };
    static constexpr size_t frameLimit = 48, totalLimit = 240000;
    static constexpr const char *styles[Count] = {"eyes", "nose", "mouth"};
    static constexpr const char *timelines[Count] = {"eyeFrames", "noseFrames", "mouthFrames"};
    static constexpr const char *colors[Colors] = {"iris", "otherIris", "noseTint", "mouthTint"};
    static constexpr Size dimensions[Count] = {{512, 192}, {256, 192}, {256, 160}};
    std::array<std::optional<int>, Count> style{};
    std::array<std::optional<int>, Colors> tints{};
    std::array<vector<FaceFrame>, Count> frames;
    bool operator==(const FaceArt &) const = default;
    bool empty() const { return *this == FaceArt{}; }
    bool valid() const;
    int kind(int channel) const { return style[channel].value_or(0); }
    uint32_t active() const;
    uint32_t ink() const;
    bool mesh() const { return (active() & ~ink()) != 0; }
    size_t points() const;
    static FaceFrame starter(int channel, bool light);
    SCFaceParts native(SCCreatorFace, int iris, int otherIris, int nose) const;
};
struct FrameSelection {
    int channel = -1, index = -1; // Only the drawing editor pins a frame.
};
} // namespace win
