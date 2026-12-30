#include "SavedPalette.hpp"

namespace win {
namespace {
constexpr auto field = L"SavedPalettes.v1";
constexpr size_t maxBytes =
    3 + SavedPalette::limit * (3 + letters::byteLimit + 3 * SavedPalette::colors);
} // namespace

int SavedPalette::Set::index(uint32_t rgb) const {
    const auto it = std::find(swatches.begin(), swatches.end(), rgb);
    return it == swatches.end() ? -1 : int(it - swatches.begin());
}

wstring SavedPalette::cleanName(const wstring &raw) {
    // Palette names can be longer than pet names. Keep the editor's normal
    // UTF-16 character boundaries and strip whitespace at either end.
    constexpr auto space = L" \t\r\n\v\f\u00a0\u1680\u2000\u2001\u2002\u2003\u2004\u2005\u2006"
                           L"\u2007\u2008\u2009\u200a\u2028\u2029\u202f\u205f\u3000";
    const auto first = raw.find_first_not_of(space);
    if (first == wstring::npos)
        return {};
    wstring title;
    letters::replace(title, 0, 0, raw.substr(first), nameLimit);
    const auto last = title.find_last_not_of(space);
    if (last == wstring::npos)
        return {};
    title.resize(last + 1);
    return title;
}
bool SavedPalette::available(const wstring &name, int except) const {
    const auto title = cleanName(name);
    if (title.empty())
        return false;
    for (int i = 0; i < size(); ++i)
        if (i != except &&
            CompareStringOrdinal(title.c_str(), -1, sets[i].name.c_str(), -1, TRUE) == CSTR_EQUAL)
            return false;
    return true;
}
bool SavedPalette::select(int i) {
    if (i < 0 || i >= size() || i == active)
        return false;
    active = i;
    return true;
}
bool SavedPalette::create(const wstring &name, uint32_t rgb) {
    if (size() == limit || rgb > 0xffffff || !available(name))
        return false;
    sets.push_back({cleanName(name), {rgb}});
    active = size() - 1;
    return true;
}
bool SavedPalette::rename(const wstring &name) {
    if (!current() || !available(name, active))
        return false;
    const auto title = cleanName(name);
    if (title == current()->name)
        return false;
    sets[active].name = title;
    return true;
}
bool SavedPalette::erase() {
    if (!current())
        return false;
    sets.erase(sets.begin() + active);
    active = std::min(active, size() - 1);
    return true;
}
bool SavedPalette::add(uint32_t rgb) {
    const auto *set = current();
    if (!set || rgb > 0xffffff || set->swatches.size() >= colors || set->index(rgb) >= 0)
        return false;
    sets[active].swatches.push_back(rgb);
    return true;
}
bool SavedPalette::remove(uint32_t rgb) {
    if (!current() || current()->swatches.size() <= 1)
        return false;
    return std::erase(sets[active].swatches, rgb) != 0;
}

// One value keeps the active index and its named swatches together. Each
// name is a length-prefixed UTF-8 string; colors are exactly three bytes.
vector<uint8_t> SavedPalette::encode() const {
    vector<uint8_t> bytes{1, uint8_t(size()), uint8_t(active + 1)};
    for (const auto &set : sets) {
        const auto title = narrow(set.name);
        bytes.push_back(uint8_t(title.size()));
        bytes.push_back(uint8_t(title.size() >> 8));
        bytes.insert(bytes.end(), title.begin(), title.end());
        bytes.push_back(uint8_t(set.swatches.size()));
        for (const auto rgb : set.swatches) {
            bytes.push_back(uint8_t(rgb >> 16));
            bytes.push_back(uint8_t(rgb >> 8));
            bytes.push_back(uint8_t(rgb));
        }
    }
    return bytes;
}
std::optional<SavedPalette> SavedPalette::decode(const vector<uint8_t> &bytes) {
    if (bytes.size() < 3 || bytes.size() > maxBytes || bytes[0] != 1 || bytes[1] > limit ||
        bytes[2] > bytes[1] || (bytes[1] && !bytes[2]))
        return {};
    SavedPalette library;
    size_t i = 3;
    for (unsigned n = 0; n < bytes[1]; ++n) {
        if (i + 2 > bytes.size())
            return {};
        const size_t length = bytes[i] + 256 * bytes[i + 1];
        i += 2;
        if (!length || length > letters::byteLimit || i + length >= bytes.size())
            return {};
        const std::string text(reinterpret_cast<const char *>(bytes.data() + i), length);
        const auto title = wide(text.c_str());
        if (narrow(title) != text || cleanName(title) != title || !library.available(title))
            return {};
        i += length;
        const int count = bytes[i++];
        if (!count || count > colors || i + count * 3 > bytes.size())
            return {};
        Set set{title, {}};
        for (int j = 0; j < count; ++j) {
            const auto rgb = uint32_t(bytes[i] << 16 | bytes[i + 1] << 8 | bytes[i + 2]);
            if (set.index(rgb) >= 0)
                return {};
            set.swatches.push_back(rgb);
            i += 3;
        }
        library.sets.push_back(std::move(set));
    }
    if (i != bytes.size())
        return {};
    library.active = int(bytes[2]) - 1;
    return library;
}
void SavedPalette::load(HKEY root) {
    *this = {};
    if (!root)
        return;
    vector<uint8_t> bytes(maxBytes);
    DWORD size = DWORD(bytes.size());
    if (RegGetValueW(root, nullptr, field, RRF_RT_REG_BINARY, nullptr, bytes.data(), &size) !=
        ERROR_SUCCESS)
        return;
    bytes.resize(size);
    if (auto loaded = decode(bytes))
        *this = std::move(*loaded);
}
void SavedPalette::save(HKEY root) const {
    if (!root)
        return;
    const auto bytes = encode();
    RegSetValueExW(root, field, 0, REG_BINARY, bytes.data(), DWORD(bytes.size()));
}
} // namespace win
