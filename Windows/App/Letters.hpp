#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace win::letters {
inline constexpr size_t nameLimit = 18, byteLimit = 512;
// WM_CHAR also carries control keystrokes. Keep format characters for
// line cleanup so a joiner can connect two emoji across separate events.
constexpr bool typed(wchar_t c) { return c >= 32 && (c < 127 || c >= 160); }
/// UTF-16 offsets of whole characters, including both endpoints.
std::vector<size_t> stops(const std::wstring &text);
std::vector<std::pair<size_t, size_t>> emojiRanges(const std::wstring &text);
std::wstring clean(const std::wstring &name, size_t bytes = byteLimit);
/// Replace a selection, leaving the unselected suffix intact. Returns the new caret.
size_t replace(std::wstring &text, size_t first, size_t last, const std::wstring &input, size_t limit,
               size_t budget = byteLimit);
} // namespace win::letters
