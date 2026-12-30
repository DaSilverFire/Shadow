#include "SoundFormat.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace win::sounds {
namespace {
using Bytes = std::string_view;
constexpr char bad[] = "Choose a valid PCM or floating-point WAVE file.";
constexpr char lengthError[] = "Choose a nonempty audio clip up to 30 seconds long.";
void need(bool good, const char *issue = bad) {
    if (!good) throw std::runtime_error(issue);
}
uint32_t le(Bytes b, size_t off, unsigned count = 4) {
    need(off <= b.size() && count <= b.size() - off);
    uint32_t result = 0;
    for (unsigned j = 0; j < count; ++j)
        result |= uint32_t(uint8_t(b[off + j])) << (8 * j);
    return result;
}
void put(std::string &out, uint32_t v, int n = 4) {
    for (int i = 0; i < n; ++i) out.push_back(char(v >> (i * 8)));
}
int16_t pcm(double v) {
    return int16_t(std::lround(std::clamp(v * 32768., -32768., 32767.)));
}
} // namespace

Samples convert(const std::vector<float> &source, int hz) {
    need(hz >= 8000 && hz <= 192000, "Choose a sample rate between 8 and 192 kHz.");
    need(!source.empty() && source.size() <= size_t(hz) * 30, lengthError);
    for (float v : source) need(std::isfinite(v));
    const size_t count = (source.size() * uint64_t(rate) + hz / 2) / hz;
    need(count > 0 && count <= maxFrames, lengthError);
    Samples result(count);
    if (hz == rate) {
        std::transform(source.begin(), source.end(), result.begin(), pcm);
    } else {
        // A windowed sinc removes out-of-band content before downsampling.
        // Normalize each phase so conversion preserves gain even at odd rates.
        constexpr int phases = 512;
        const double cutoff = std::min(1., double(rate) / hz);
        const int radius = int(std::ceil(10. / cutoff)), taps = 2 * radius;
        std::vector<float> filters(size_t(phases) * taps);
        for (int k = 0; k < phases; ++k) {
            auto *w = filters.data() + k * taps;
            double sum = 0;
            for (int i = 0; i < taps; ++i) {
                const double t = i - radius + 1 - double(k) / phases;
                const double a = std::numbers::pi * cutoff * t;
                const double v = std::numbers::pi * t / radius;
                const double weight = (a == 0 ? 1. : std::sin(a) / a) *
                                      (.42 + .5 * std::cos(v) + .08 * std::cos(2 * v));
                w[i] = float(weight);
                sum += weight;
            }
            for (int i = 0; i < taps; ++i) w[i] = float(w[i] / sum);
        }
        for (size_t j = 0; j < count; ++j) {
            const auto time = j * uint64_t(hz);
            const int start = int(time / rate) - radius + 1;
            const auto *w = filters.data() + (time % rate) * phases / rate * taps;
            double value = 0;
            for (int i = 0; i < taps; ++i)
                value += w[i] * source[std::clamp(start + i, 0, int(source.size()) - 1)];
            result[j] = pcm(value);
        }
    }
    // Apply this once at import. Never normalize or repeatedly taper a saved clip.
    const size_t fade = std::min<size_t>(48, std::max<size_t>(1, count / 4));
    for (size_t i = 0; i < fade; ++i) {
        const double gain = .5 - .5 * std::cos(std::numbers::pi * i / fade);
        for (size_t j : {i, count - 1 - i}) result[j] = int16_t(std::lround(result[j] * gain));
    }
    return result;
}

Samples decodeWave(Bytes b) {
    need(b.size() >= 44 && b.size() <= maxBytes && b.substr(0, 4) == "RIFF" &&
         le(b, 4) == b.size() - 8 && b.substr(8, 4) == "WAVE");
    Bytes format, audio;
    size_t chunks = 0;
    for (size_t at = 12; at < b.size();) {
        need(b.size() - at >= 8 && ++chunks <= 8192);
        const auto tag = b.substr(at, 4);
        const size_t n = le(b, at + 4);
        at += 8;
        need(n <= b.size() - at);
        if (tag == "fmt ") {
            need(format.empty() && n >= 16);
            format = b.substr(at, n);
        } else if (tag == "data") {
            need(audio.empty() && n);
            audio = b.substr(at, n);
        }
        at += n;
        if ((n & 1) && at < b.size()) ++at;
    }
    need(format.size() >= 16 && !audio.empty());
    int kind = int(le(format, 0, 2));
    const auto channels = le(format, 2, 2), hz = le(format, 4), stride = le(format, 12, 2),
               bits = le(format, 14, 2);
    if (kind == 0xfffe) {
        need(format.size() >= 40 && le(format, 16, 2) >= 22 &&
             le(format, 16, 2) + 18 <= format.size() && le(format, 18, 2) <= bits &&
             le(format, 28) == 0x100000 && le(format, 32) == 0xaa000080 && le(format, 36) == 0x719b3800);
        kind = int(le(format, 24));
    }
    need((kind == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) ||
         (kind == 3 && (bits == 32 || bits == 64)));
    need(hz >= 8000 && hz <= 192000 && channels >= 1 && channels <= 8 &&
         stride == channels * bits / 8 && le(format, 8) == hz * stride && audio.size() % stride == 0);
    const size_t frames = audio.size() / stride;
    need(frames && frames <= size_t(hz) * 30, lengthError);
    std::vector<float> mono(frames);
    for (size_t i = 0, at = 0; i < frames; ++i) {
        double sum = 0;
        for (unsigned c = 0; c < channels; ++c, at += bits / 8) {
            if (kind == 3) {
                const double v = bits == 32 ? double(std::bit_cast<float>(le(audio, at))) :
                    std::bit_cast<double>((uint64_t(le(audio, at + 4)) << 32) | le(audio, at));
                need(std::isfinite(v));
                sum += std::clamp(v, -1., 1.);
            } else if (bits == 8) {
                sum += (int(uint8_t(audio[at])) - 128) / 128.;
            } else {
                const uint32_t word = le(audio, at, bits / 8) << (32 - bits);
                sum += std::bit_cast<int32_t>(word) / 2147483648.;
            }
        }
        mono[i] = float(sum / channels);
    }
    return convert(mono, int(hz));
}

std::string wave(const Samples &samples) {
    need(!samples.empty() && samples.size() <= maxFrames, lengthError);
    const auto n = uint32_t(samples.size() * 2);
    std::string out = "RIFF";
    out.reserve(n + 44);
    put(out, n + 36);
    out += "WAVEfmt ";
    put(out, 16);
    put(out, 1, 2);
    put(out, 1, 2);
    put(out, rate);
    put(out, 2 * rate);
    put(out, 2, 2);
    put(out, 16, 2);
    out += "data";
    put(out, n);
    for (int16_t sample : samples) put(out, uint16_t(sample), 2);
    return out;
}

Samples unpack(Bytes b) {
    need(b.size() > 44 && !(b.size() % 2) && b.size() <= maxWave &&
         b.substr(0, 4) == "RIFF" && le(b, 4) == b.size() - 8 && b.substr(8, 8) == "WAVEfmt " &&
         le(b, 16) == 16 && le(b, 20) == 0x10001 && le(b, 24) == rate &&
         le(b, 28) == 2 * rate && le(b, 32) == 0x100002 && b.substr(36, 4) == "data" &&
         le(b, 40) == b.size() - 44);
    Samples result((b.size() - 44) / 2);
    for (size_t i = 0; i < result.size(); ++i)
        result[i] = std::bit_cast<int16_t>(uint16_t(le(b, 44 + 2 * i, 2)));
    return result;
}
} // namespace win::sounds
