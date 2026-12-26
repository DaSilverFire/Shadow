#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace shadow {
/// Overlap matching for the soft, low pulses of a recorded purr. This runs
/// once on the first audible cue at a new playback rate. It never changes
/// pitch, allocates a player or touches the live pose or the pointer.
inline void matchBreaths(const int16_t *source, int count, int16_t *out, int frames) {
    if (count == frames) {
        std::memcpy(out, source, frames * sizeof(int16_t));
        return;
    }
    // At 24 kHz these are 40 ms steps with 30 ms crossfades. Matching
    // neighboring waves keeps the soft rattle across a change of breath.
    constexpr int step = 960, overlap = 720, search = 488;
    const double ratio = double(count) / frames;
    for (int k = 0; k < frames; k += step) {
        const int take = std::min(step + overlap, frames - k);
        const int desired = std::clamp(int(k * ratio), 0, count - take);
        int at = desired;
        const int common = k == 0 ? 0 : std::min(take, overlap);
        if (common) {
            const int low = std::max(0, desired - search);
            const int high = std::min(count - take, desired + search);
            double best = -2;
            // Downsample for the search only. All samples reach the mixer.
            const auto compare = [&](int offset) {
                double power = 1, dot = 0;
                for (int i = 0; i < common; i += 8) {
                    const double a = out[k + i], b = source[offset + i];
                    power += a * a + b * b;
                    dot += 2 * a * b;
                }
                const double score = dot / power - .046 * std::abs(offset - desired) / search;
                if (score > best) {
                    best = score;
                    at = offset;
                }
            };
            for (int j = low; j <= high; j += 8)
                compare(j);
            for (int j = std::max(low, at - 7), end = std::min(high, at + 7); j <= end; ++j)
                compare(j);
        }
        for (int i = 0; i < common; ++i) {
            const double u = double(i) / overlap;
            const double a = out[k + i], b = source[at + i];
            out[k + i] = int16_t(a + (b - a) * u * u * (3 - 2 * u));
        }
        std::memcpy(out + k + common, source + at + common, (take - common) * sizeof(int16_t));
    }
    const int fade = std::min(frames / 2, 556);
    for (int i = 0; i < fade; ++i) {
        const double k = double(i) / fade;
        out[i] = int16_t(out[i] * k);
        out[frames - 1 - i] = int16_t(out[frames - 1 - i] * k);
    }
}
} // namespace shadow
