// Pet names use extended grapheme clusters, as in PetProfile.swift. The editor,
// profile and portable file must agree even on older versions of Windows.
#include "Letters.hpp"
#include <algorithm>
#include <cstdint>
#include <iterator>

namespace win::letters {
namespace {
using std::wstring;
// The high bits are the first code point of a range. The low ten bits give
// Grapheme_Cluster_Break, Indic_Conjunct_Break, pictograph, trim and control.
constexpr uint32_t ranges[] = {
#include "LetterData.inc"
};
enum Break { Other, Control, CR, Extend, L, LF, LV, LVT, T, V, Spacing, Prepend, Regional, ZWJ = 17 };
enum Indic { None, Consonant, Join, Linker };
constexpr int picture = 128, trim = 256, separator = 512;
int properties(uint32_t c) {
    if (c >= 0xac00 && c <= 0xd7a3)
        return (c - 0xac00) % 28 ? LVT : LV;
    const auto next = std::upper_bound(std::begin(ranges), std::end(ranges), (c << 10) | 1023u);
    return int(next[-1] & 1023u);
}
uint32_t read(const wstring &s, size_t &i) {
    const uint32_t hi = s[i++];
    if (hi < 0xd800 || hi > 0xdfff)
        return hi;
    if (hi < 0xdc00 && i < s.size() && s[i] >= 0xdc00 && s[i] <= 0xdfff)
        return 0x10000 + ((hi - 0xd800) << 10) + (s[i++] - 0xdc00);
    return 0xfffd;
}
size_t bytes(const wstring &s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size();) {
        const auto c = read(s, i);
        n += c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    }
    return n;
}
wstring line(const wstring &s, bool strip) {
    wstring out;
    size_t end = 0;
    for (size_t i = 0; i < s.size();) {
        const auto begin = i;
        const auto c = read(s, i);
        const int flags = properties(c);
        if (strip && out.empty() && (flags & (separator | trim)))
            continue;
        if (flags & separator)
            out += L' ';
        else if (c == 0xfffd)
            out += L'\ufffd';
        else
            out.append(s, begin, i - begin);
        if (!(flags & (separator | trim)))
            end = out.size();
    }
    if (strip)
        out.resize(end);
    return out;
}
bool hard(int b) { return b == CR || b == LF || b == Control; }
} // namespace

std::vector<size_t> stops(const std::wstring &s) {
    std::vector<size_t> out{0};
    int before = Other, flags = 0;
    bool pictographic = false, joined = false, consonant = false, linked = false;
    for (size_t i = 0; i < s.size();) {
        const size_t at = i;
        const int p = properties(read(s, i)), b = p & 31, indic = (p >> 5) & 3;
        // UAX #29, GB3–GB13. Only adjacent regional indicators pair up.
        const bool hangul = (before == L && (b == L || b == V || b == LV || b == LVT)) ||
                            ((before == LV || before == V) && (b == V || b == T)) ||
                            ((before == LVT || before == T) && b == T);
        const bool glue = hangul || b == Extend || b == ZWJ || b == Spacing || before == Prepend ||
                          (linked && indic == Consonant) || (joined && (p & picture)) || (b == Regional && flags % 2);
        if (at && !(before == CR && b == LF) && (hard(before) || hard(b) || !glue))
            out.push_back(at);
        flags = b == Regional ? flags + 1 : 0;
        joined = b == ZWJ && pictographic;
        if (b != Extend)
            pictographic = (p & picture) != 0;
        if (indic == Linker)
            linked = consonant;
        else if (indic != Join)
            consonant = indic == Consonant, linked = false;
        before = b;
    }
    if (!s.empty())
        out.push_back(s.size());
    return out;
}

std::vector<std::pair<size_t, size_t>> emojiRanges(const std::wstring &text) {
    std::vector<std::pair<size_t, size_t>> runs;
    if (std::none_of(text.begin(), text.end(), [](wchar_t c) { return c >= 0xa9; }))
        return runs;
    const auto edges = stops(text);
    for (size_t j = 1; j < edges.size(); ++j) {
        for (size_t i = edges[j - 1]; i < edges[j];) {
            const auto c = read(text, i);
            const int p = properties(c);
            if (!(p & picture) && (p & 31) != Regional && c != 0xfe0f && c != 0x20e3)
                continue;
            // Set one font for the entire cluster, including modifiers and joiners.
            if (!runs.empty() && runs.back().second == edges[j - 1])
                runs.back().second = edges[j];
            else
                runs.emplace_back(edges[j - 1], edges[j]);
            break;
        }
    }
    return runs;
}

std::wstring clean(const std::wstring &name, size_t budget) {
    auto s = line(name, true);
    const auto ends = stops(s);
    size_t n = std::min(nameLimit, ends.size() - 1);
    s.resize(ends[n]);
    while (n && bytes(s) > budget)
        s.resize(ends[--n]);
    return line(s, true);
}

size_t replace(std::wstring &s, size_t first, size_t last, const std::wstring &input, size_t limit, size_t budget) {
    // Only consider complete input clusters. A pasted accent, emoji modifier or
    // joiner may attach to the character before or after the insertion point.
    const auto insert = line(input, false);
    const auto ends = stops(insert);
    size_t n = std::min(ends.size() - 1, limit + 1);
    for (;;) {
        auto candidate = s.substr(0, first) + insert.substr(0, ends[n]) + s.substr(last);
        const auto places = stops(candidate);
        if (places.size() <= limit + 1 && bytes(candidate) <= budget) {
            s.swap(candidate);
            return *std::lower_bound(places.begin(), places.end(), first + ends[n]);
        }
        if (!n)
            return first;
        --n;
    }
}
} // namespace win::letters
