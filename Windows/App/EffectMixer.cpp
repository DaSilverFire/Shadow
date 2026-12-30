#include "EffectMixer.hpp"

namespace win {
double EffectMixer::gap(Noise n) {
    switch (n) {
    case Noise::HighPing:
    case Noise::LowPing:
    case Noise::Tonic:
    case Noise::Third:
    case Noise::Fifth:
    case Noise::Sixth:
    case Noise::Chord:
    case Noise::DrumL:
    case Noise::DrumR:
    case Noise::Flam:
    case Noise::Chime:
    case Noise::Twinkle:
        return .032;
    default:
        return .080;
    }
}

int EffectMixer::trigger(Noise n, double volume, bool preview, double trim, double t, Resource bank,
                         sounds::Audio replacement) {
    if (n <= Noise::None || n >= Noise::Count || count >= capacity || !std::isfinite(t) ||
        !std::isfinite(volume) || volume <= 0 || !std::isfinite(trim) || trim <= 0 ||
        (replacement && (replacement->empty() || replacement->size() > sounds::maxFrames)) ||
        t - std::max(last[0], last[1]) + 1.e-9 < gap(n))
        return -1;
    const auto busy = [&](size_t slot) {
        return std::any_of(playing.begin(), playing.begin() + count,
                           [&](const Playing &p) { return p.clip == slot; });
    };
    for (int i = 0; i < SCSoundTakes; ++i) {
        const int take = (next[size_t(n)] + i) % SCSoundTakes;
        // Changing a clip must not allow more than three overlapping takes.
        if (std::any_of(playing.begin(), playing.begin() + count, [&](const Playing &p) {
                return clips[p.clip].effect == n && clips[p.clip].take == take;
            })) continue;
        size_t slot = 0;
        while (slot < buffers && (clips[slot].effect != n || clips[slot].take != take ||
                                  clips[slot].replacement != replacement))
            ++slot;
        if (busy(slot))
            continue;
        if (slot == buffers) {
            auto samples = replacement ? vector<int16_t>{} : Foley::sample(n, take, bank);
            if (!replacement && samples.empty())
                return -1;
            if (buffers == cacheLimit) {
                static_assert(cacheLimit > capacity);
                for (size_t j = 0; j < buffers; ++j)
                    if (!busy(j) && (slot == buffers || clips[j].used < clips[slot].used))
                        slot = j;
            } else
                ++buffers;
            clips[slot] = {n, take, 0, std::move(samples), std::move(replacement)};
        }
        clips[slot].used = ++serial;
        trim = std::min(trim, 1.);
        const double gain = std::min(volume, 1.) * trim;
        playing[count++] = {slot, 0, trim, gain, gain, 1., preview, false};
        last[preview] = t;
        return take;
    }
    return -1;
}

EffectMixer::Block EffectMixer::mix(int16_t *output) {
    Block block;
    block.audible = count != 0;
    double sum[frames]{};
    size_t keep = 0;
    for (size_t i = 0; i < count; ++i) {
        auto &p = playing[i];
        const auto &clip = clips[p.clip];
        const auto &samples = clip.replacement ? *clip.replacement : clip.samples;
        if (!p.position)
            block.starts[block.count++] = {clip.effect, clip.take};
        const double step = (p.target - p.gain) / frames;
        for (size_t j = 0; j < frames && p.position < samples.size() && p.remaining > 0; ++j) {
            sum[j] += samples[p.position++] * p.gain * p.remaining;
            p.gain += step;
            if (p.fading)
                p.remaining -= 1. / (.02 * Foley::rate);
        }
        p.gain = p.target;
        if (p.position != samples.size() && p.remaining > 1.e-9)
            playing[keep++] = p;
    }
    count = keep;
    for (size_t i = 0; i < frames; ++i) {
        // Leave individual takes unchanged. Round off only the peaks of
        // unusually dense overlapping notes, without wrapping or clipping.
        double value = sum[i];
        if (std::abs(value) > 28000.)
            value = std::copysign(28000. + 4767. * std::tanh((std::abs(value) - 28000.) / 4767.), value);
        output[i] = int16_t(std::lround(value));
    }
    return block;
}

void EffectMixer::submitted(const Block &block) {
    for (size_t i = 0; i < block.count; ++i) {
        const auto &start = block.starts[i];
        next[size_t(start.effect)] = (start.take + 1) % SCSoundTakes;
    }
}

void EffectMixer::quiet(bool previewOnly) {
    last[1] = never;
    if (!previewOnly) {
        last[0] = never;
        next.fill(0);
    }
    size_t keep = 0;
    for (size_t i = 0; i < count; ++i) {
        auto &p = playing[i];
        if (!previewOnly || p.preview) {
            if (!p.position)
                continue;
            p.fading = true;
        }
        playing[keep++] = p;
    }
    count = keep;
}

void EffectMixer::level(double volume) {
    if (!std::isfinite(volume) || volume <= 0)
        return quiet(false);
    for (size_t i = 0; i < count; ++i) {
        auto &p = playing[i];
        if (!p.fading)
            p.target = std::min(volume, 1.) * p.trim;
    }
}

void EffectMixer::discard() {
    count = 0;
    last[0] = last[1] = never;
}
} // namespace win
