// Uncompressed AIFF, AIFC and CAF files from an audio editor. Work in
// sample frames and share the WAVE resampler and import taper.
#include "SoundFormat.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace win::sounds {
namespace {
using Bytes = std::string_view;
void check(bool ok) {
    if (!ok) throw std::runtime_error("Choose an uncompressed AIFF or CAF file up to 30 seconds long.");
}
uint64_t number(Bytes b, size_t at, unsigned n, bool little = false) {
    check(n <= 8 && at <= b.size() && n <= b.size() - at);
    uint64_t v = 0;
    for (unsigned i = 0; i < n; ++i)
        v = (v << 8) | uint8_t(b[at + (little ? n - 1 - i : i)]);
    return v;
}
} // namespace
Samples decodeInterchange(Bytes b, bool caf) {
    check(b.size() >= 32 && b.size() <= maxBytes);
    const bool compressed = !caf && b.substr(8, 4) == "AIFC";
    if (caf) check(b.starts_with("caff") && number(b, 4, 2) == 1 && number(b, 6, 2) == 0);
    else check(b.starts_with("FORM") && number(b, 4, 4) == b.size() - 8 &&
               (compressed || b.substr(8, 4) == "AIFF"));
    Bytes fmt, data;
    const auto skip = caf ? 12u : 8u;
    size_t chunks = 0;
    for (size_t pos = caf ? 8 : 12; pos < b.size();) {
        check(b.size() - pos >= skip && ++chunks <= 8192);
        const auto tag = b.substr(pos, 4);
        size_t n = size_t(number(b, pos + 4, skip - 4));
        pos += skip;
        if (caf && tag == "data" && n == SIZE_MAX) n = b.size() - pos;
        check(n <= b.size() - pos);
        if (tag == (caf ? "desc" : "COMM")) {
            check(n && fmt.empty());
            fmt = b.substr(pos, n);
        } else if (tag == (caf ? "data" : "SSND")) {
            check(n && data.empty());
            data = b.substr(pos, n);
        }
        pos += n;
        if (!caf && (n & 1) && pos < b.size()) ++pos;
    }

    double frequency = 0;
    size_t channels = 0, declared = 0;
    unsigned bits = 0;
    bool little = false, floating = false;
    if (caf) {
        check(fmt.size() == 32 && fmt.substr(8, 4) == "lpcm" && number(fmt, 20, 4) == 1);
        frequency = std::bit_cast<double>(number(fmt, 0, 8));
        const auto flags = number(fmt, 12, 4);
        check((flags & ~3ull) == 0);
        floating = flags & 1;
        little = flags & 2;
        channels = size_t(number(fmt, 24, 4));
        bits = unsigned(number(fmt, 28, 4));
        check(number(fmt, 16, 4) == channels * (bits / 8) && data.size() >= 4);
        data.remove_prefix(4);
    } else {
        check(fmt.size() >= (compressed ? 22 : 18) && data.size() >= 8);
        channels = size_t(number(fmt, 0, 2));
        declared = size_t(number(fmt, 2, 4));
        bits = unsigned(number(fmt, 6, 2));
        const int exponent = int(number(fmt, 8, 2)) - 16383;
        check(exponent >= 12 && exponent < 18);
        frequency = std::ldexp(double(number(fmt, 10, 8)), exponent - 63);
        if (compressed) {
            const auto kind = fmt.substr(18, 4);
            little = kind == "sowt";
            floating = (bits == 32 && (kind == "fl32" || kind == "FL32")) ||
                       (bits == 64 && (kind == "fl64" || kind == "FL64"));
            check(little || floating || kind == "NONE" || kind == "twos");
        }
        const size_t offset = size_t(number(data, 0, 4));
        check(offset <= data.size() - 8);
        data.remove_prefix(8 + offset);
    }
    check(std::isfinite(frequency) && frequency >= 8000 && frequency <= 192000 &&
          frequency == std::floor(frequency) && channels > 0 && channels <= 8 &&
          (floating ? (bits == 32 || bits == 64) : (bits == 8 || bits == 16 || bits == 24 || bits == 32)));
    const auto stride = channels * (bits / 8);
    const size_t frames = data.size() / stride;
    check(frames && frames * stride == data.size() && (caf || frames == declared) &&
          frames <= size_t(frequency) * 30);
    std::vector<float> buffer(frames);
    size_t pos = 0;
    for (auto &sample : buffer) {
        double v = 0;
        for (size_t c = 0; c < channels; ++c, pos += bits / 8) {
            const auto word = number(data, pos, bits / 8, little);
            if (floating) {
                const auto value = bits == 32 ? double(std::bit_cast<float>(uint32_t(word))) : std::bit_cast<double>(word);
                check(std::isfinite(value));
                v += std::clamp(value, -1., 1.);
            } else {
                v += std::bit_cast<int32_t>(uint32_t(word) << (32 - bits)) / 2147483648.;
            }
        }
        sample = float(v / channels);
    }
    return convert(buffer, int(frequency));
}
} // namespace win::sounds
