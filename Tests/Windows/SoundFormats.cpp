// Synthetic pulses only. The decoder never starts an audio session.
#include "SoundFormat.hpp"
#include <cmath>
#include <bit>
#include <cstdio>
#include <stdexcept>
using namespace win;
namespace {
int checks;
void check(bool result, const char *why) {
    ++checks;
    if (!result) throw std::runtime_error(why);
}
void put(std::string &s, size_t at, uint32_t v, int n = 4) {
    for (int j = 0; j < n; ++j) s.at(at + j) = char(v >> (8 * j));
}
std::string pulse(int hz, int frames, int channels, int bits, bool floating = false) {
    std::string data = "RIFF....WAVEfmt ....................data....";
    const int stride = channels * (bits / 8);
    check(data.size() == 44, "test header");
    data.resize(44 + frames * stride);
    put(data, 4, data.size() - 8);
    put(data, 16, 16);
    put(data, 20, floating ? 3 : 1, 2);
    put(data, 22, channels, 2);
    put(data, 24, hz);
    put(data, 28, hz * stride);
    put(data, 32, stride, 2);
    put(data, 34, bits, 2);
    put(data, 40, data.size() - 44);
    for (int i = 0; i < frames; ++i)
        for (int c = 0; c < channels; ++c) {
            const int n = i < frames / 2 ? 1 : -1;
            const int value = c ? 0 : n * 32;
            const auto v = floating ? (!c ? (n > 0 ? 0x3e800000U : 0xbe800000U) : 0U)
                                    : bits == 8 ? unsigned(value + 128) : uint32_t(value) << (bits - 8);
            put(data, 44 + i * stride + c * bits / 8, v, bits / 8);
        }
    return data;
}
void rejects(std::string_view data) {
    try { (void)sounds::decodeWave(data); }
    catch (const std::exception &) { ++checks; return; }
    check(false, "bad audio accepted");
}
void big(std::string &b, uint64_t value, int n) {
    while (n) b.push_back(char(value >> (--n * 8)));
}
void interchange() {
    const auto reference = sounds::decodeWave(pulse(24000, 480, 1, 16));
    for (bool caf : {false, true}) {
        for (bool little : {false, true}) {
            std::string s;
            if (caf) {
                s = "caff";
                big(s, 0x10000, 4);
                s += "desc";
                big(s, 32, 8);
                big(s, std::bit_cast<uint64_t>(24000.), 8);
                s += "lpcm";
                for (int n : {little ? 2 : 0, 2, 1, 1, 16}) big(s, n, 4);
                s += "data";
                big(s, 964, 8);
                big(s, 0, 4);
            } else {
                s = "FORM";
                big(s, (little ? 52 : 46) + 960, 4);
                s += little ? "AIFCCOMM" : "AIFFCOMM";
                big(s, little ? 24 : 18, 4);
                big(s, 1, 2);
                big(s, 480, 4);
                big(s, 16, 2);
                big(s, 16383 + 14, 2);
                big(s, uint64_t(24000) << 49, 8);
                if (little) {
                    s += "sowt";
                    big(s, 0, 2);
                }
                s += "SSND";
                big(s, 968, 4);
                big(s, 0, 8);
            }
            for (int i = 0; i < 480; ++i)
                big(s, (i < 240 ? 0x2000 : 0xe000) >> (little ? 8 : 0), 2);
            check(sounds::decodeInterchange(s, caf) == reference, "AIFF/CAF decode and byte order");
            s.pop_back();
            bool refused = false;
            try { (void)sounds::decodeInterchange(s, caf); } catch (const std::exception &) { refused = true; }
            check(refused, "truncated AIFF/CAF");
        }
    }
}
} // namespace
int main() {
    try {
        interchange();
        for (int hz : {8000, 11025, 22050, 24000, 32000, 44100, 48000, 96000, 192000})
            for (int channels : {1, 2, 4, 8})
                for (int bits : {8, 16, 24, 32, -32}) {
                    const auto clip = sounds::decodeWave(pulse(hz, hz, channels, std::abs(bits), bits < 0));
                    check(clip.size() == 24000, "resample length");
                    check(!clip.front() && !clip.back(), "two silent ends");
                    check(std::abs(clip[6000] - 8192 / channels) <= 1 &&
                          std::abs(clip[18000] + 8192 / channels) <= 1, "no extra gain or channel loss");
                    check(sounds::unpack(sounds::wave(clip)) == clip, "editing does not taper twice");
                }
        const auto thirty = pulse(24000, 720000, 1, 16);
        check(sounds::decodeWave(thirty).size() == 720000, "inclusive 30 seconds");
        rejects(pulse(24000, 720001, 1, 16));
        rejects(pulse(24000, 0, 1, 16));
        rejects(pulse(24000, 220, 9, 16));
        auto stereo = pulse(44100, 440, 2, 16);
        for (size_t i = 0; i < stereo.size(); ++i) rejects(std::string_view(stereo).substr(0, i));
        for (int o : {0, 4, 8, 12, 16, 20, 22, 24, 28, 32, 34, 36, 40}) {
            auto bad = stereo;
            put(bad, o, UINT32_MAX);
            rejects(bad);
        }
        auto nan = pulse(48000, 240, 1, 32, true);
        put(nan, 48, 0x7fc00000);
        rejects(nan);
        auto odd = stereo;
        odd.insert(36, "JUNK....T ");
        put(odd, 40, 1);
        put(odd, 4, odd.size() - 8);
        check(sounds::decodeWave(odd) == sounds::decodeWave(stereo), "odd ancillary chunk");
        auto ext = stereo;
        ext.insert(36, 24, '\0');
        put(ext, 4, ext.size() - 8);
        put(ext, 16, 40);
        put(ext, 20, 0xfffe, 2);
        put(ext, 36, 22, 2);
        put(ext, 38, 16, 2);
        put(ext, 40, 3);
        put(ext, 44, 1);
        put(ext, 48, 0x00100000);
        put(ext, 52, 0xaa000080);
        put(ext, 56, 0x719b3800);
        check(sounds::decodeWave(ext) == sounds::decodeWave(stereo), "extensible PCM");
        ext[59] = 0;
        rejects(ext);
        std::printf("PASS %d audio format checks, 180 conversions, mono, 2/4/8 channels, 8-192 kHz, exact 30 seconds\n", checks);
    } catch (const std::exception &e) {
        std::printf("FAIL %s\n", e.what());
        return 1;
    }
}
