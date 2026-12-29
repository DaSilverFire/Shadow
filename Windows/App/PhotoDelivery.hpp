#pragma once
#include "Base.hpp"

namespace win::photo {
// Build the Windows bitmap in memory for apps that don't accept PNG.
// No clipboard is opened here. Tests can check the actual pixels directly.
vector<uint8_t> clipboardBitmap(const vector<uint8_t> &png);
} // namespace win::photo
