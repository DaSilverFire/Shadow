#pragma once
#include "Base.hpp"
#include "Letters.hpp"
#include <optional>

namespace win {
// A local library of named palettes shared by Creator and cursor settings.
// The RGB values are copied on use. Removing a swatch never edits its uses.
class SavedPalette {
  public:
    static constexpr int limit = 12, colors = 12, nameLimit = 28;
    struct Set {
        wstring name;
        vector<uint32_t> swatches;
        bool operator==(const Set &) const = default;
        int index(uint32_t rgb) const;
    };
    bool operator==(const SavedPalette &) const = default;
    int size() const { return int(sets.size()); }
    int selected() const { return active; }
    const Set *current() const { return active < 0 ? nullptr : &sets[size_t(active)]; }
    const Set &at(int index) const { return sets.at(size_t(index)); }
    bool select(int index);
    bool create(const wstring &name, uint32_t rgb);
    bool rename(const wstring &name);
    bool erase();
    bool add(uint32_t rgb);
    bool remove(uint32_t rgb);
    bool available(const wstring &name, int except = -1) const;
    static wstring cleanName(const wstring &raw);
    void load(HKEY root);
    void save(HKEY root) const;
    // A bounded, versioned record for the one profile value.
    vector<uint8_t> encode() const;
    static std::optional<SavedPalette> decode(const vector<uint8_t> &);

  private:
    vector<Set> sets;
    int active = -1;
};
} // namespace win
