#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace win::sounds {
using Samples = std::vector<int16_t>;
inline constexpr int rate = 24000;
inline constexpr int maxFrames = 30 * rate;
inline constexpr size_t maxBytes = 64 * 1024 * 1024;
inline constexpr size_t maxWave = 44 + 2 * maxFrames;
Samples decodeWave(std::string_view bytes);
Samples decodeInterchange(std::string_view bytes, bool caf);
Samples convert(const std::vector<float> &mono, int sourceRate);
std::string wave(const Samples &samples);
Samples unpack(std::string_view stored);
Samples importFile(const std::wstring &localPath);
} // namespace win::sounds
