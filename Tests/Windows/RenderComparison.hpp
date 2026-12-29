#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace win {
// Compare fixed-size offscreen renders. Native D3D11 hardware can round a few colours differently
// even across two draws of the very same vertex buffer. Keep coverage exact, bound each
// outlier and the total, and require a substantial visible change when applying a dye.
struct ThumbnailDifference {
    int alpha = 0, peak = 0, total = 0, aboveOne = 0, distinct = 0;
    ThumbnailDifference(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b, std::size_t size = 128) {
        if (a.size() != size * size * 4 || a.size() != b.size())
            throw std::runtime_error("thumbnail dimensions");
        for (std::size_t i = 0; i < a.size(); i += 4) {
            const int d = std::max({std::abs(int(a[i]) - b[i]), std::abs(int(a[i + 1]) - b[i + 1]),
                                    std::abs(int(a[i + 2]) - b[i + 2])});
            alpha += a[i + 3] != b[i + 3];
            peak = std::max(peak, d);
            total += d;
            aboveOne += d > 1;
            distinct += d > 24;
        }
    }
    bool matches(bool warp = false) const { return !alpha && (warp ? total == 0 : peak <= 20 && aboveOne <= 10 && total <= 128); }
    bool recoloured() const { return distinct >= 164; } // at least 1% of the thumbnail
};
// Even an unchanged vertex buffer can produce a few transient colour spikes
// under hardware MSAA. Compare the median at each channel of the fixed pose.
// Reject a different silhouette or a broad colour change on *any* draw.
using CoatDraws = std::array<std::vector<uint8_t>, 7>;
inline std::vector<uint8_t> steadyCoat(const CoatDraws &draws, std::size_t size = 128, int repeatLimit = 10) {
    for (std::size_t n = 1; n < draws.size(); ++n) {
        const ThumbnailDifference diff(draws[0], draws[n], size);
        if (diff.alpha || diff.aboveOne > repeatLimit)
            return {};
    }
    auto result = draws[0];
    std::array<uint8_t, std::tuple_size_v<CoatDraws>> values;
    for (std::size_t i = 0; i < result.size(); ++i) {
        for (std::size_t n = 0; n < draws.size(); ++n)
            values[n] = draws[n][i];
        std::sort(values.begin(), values.end());
        result[i] = values[values.size() / 2];
    }
    return result;
}
} // namespace win
