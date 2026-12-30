#include "CreatorBook.hpp"
#include "PetJson.hpp"
#include "ProfileRoot.hpp"
#include "UpdatePackage.hpp"
#include <filesystem>
#include <shlobj.h>

namespace win {
namespace {
using namespace exchange;
using Path = std::filesystem::path;
constexpr auto drawerError = "The saved accessory drawer could not be opened. The existing file has been kept.";
Path checked(const wstring &folder, bool create) {
    Path p(folder);
    require(!p.empty() && p.is_absolute() && p.root_name().native().size() == 2 && p != p.root_path(), storage);
    for (const auto &d : {p.parent_path(), p}) {
        if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES) {
            if (!create) return {};
            require(CreateDirectoryW(d.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS, storage);
        }
        require(updates::isPlain(d, true), storage);
    }
    return p;
}
bool plainFile(const Path &path) {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        require(GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND, storage);
        return false;
    }
    require(updates::isPlain(path, false), storage);
    return true;
}
void validItem(const DrawerItem &item) {
    require(!item.name.empty() && item.name == letters::clean(item.name) && !item.parts.empty(), drawerError);
    const int mount = item.parts.front().mount;
    for (const auto &p : item.parts) require(p.mount == mount && p.valid(), drawerError);
    for (const auto &m : item.decals) require(m.mount == mount, drawerError);
}
} // namespace

CreatorStore::CreatorStore(const wstring &directory, const wstring &id, const wstring &body) {
    Path root(directory);
    if (root.empty()) {
        PWSTR app = nullptr;
        require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &app)), storage);
        root = Path(app) / SHADOW_DATA_FOLDER;
        CoTaskMemFree(app);
    }
    folder = (root / L"Creator").wstring();
    // Only an app-generated filename is ever used, even for an imported pet.
    uint64_t key = 14695981039346656037ull;
    for (const auto ch : id + L"/" + body)
        key = (key ^ uint16_t(ch)) * 1099511628211ull;
    file = L"Draft-" + std::to_wstring(key) + L".shadowpet";
}
bool CreatorStore::hasDraft() const {
    const auto p = checked(folder, false);
    return !p.empty() && plainFile(p / file);
}
void CreatorStore::save(const Profile &profile) const {
    const auto p = checked(folder, true) / file;
    const bool overwrite = plainFile(p);
    exchange::write(p.wstring(), profile, {}, overwrite);
}
PetDraft CreatorStore::read() const {
    require(hasDraft(), storage);
    return exchange::read((Path(folder) / file).wstring(), SCSpeciesCat);
}
void CreatorStore::discard() const {
    if (hasDraft()) require(DeleteFileW((Path(folder) / file).c_str()) != 0, storage);
}
vector<DrawerItem> CreatorStore::drawer() const {
    const auto folderPath = checked(folder, false);
    if (folderPath.empty()) return {};
    const auto p = folderPath / L"Drawer.json";
    if (!plainFile(p)) return {};
    try {
        const auto bytes = readBytes(p.wstring());
        require(bytes.size() <= (1u << 20), drawerError);
        const auto data = parse(bytes);
        const auto &items = list(data, "items");
        const int version = integer(data.at("version"), 2);
        require(version >= 1 && items.size() <= capacity, drawerError);
        vector<DrawerItem> saved;
        for (const auto &entry : items) {
            const auto design = decodeCreator(entry.at("design").dump());
            require(design && design->face.empty() && design->dabs.empty() && design->expressions.empty(), drawerError);
            auto other = design->detail;
            if (version == 2) other.decals.clear();
            require(other.empty(), drawerError);
            saved.push_back({wide(word(entry.at("name")).c_str()), design->parts, design->detail.decals});
            validItem(saved.back());
        }
        return saved;
    } catch (const std::exception &) { throw std::runtime_error(drawerError); }
}
void CreatorStore::keep(const vector<DrawerItem> &items) const {
    require(items.size() <= capacity, drawerError);
    Json entries = Json::array();
    int version = 1;
    for (const auto &item : items) {
        validItem(item);
        CreatorDesign design;
        design.parts = item.parts;
        design.detail.decals = item.decals;
        if (!item.decals.empty()) version = 2;
        entries.push_back({{"name", narrow(item.name)}, {"design", parse(encodeCreator(design))}});
    }
    const auto p = checked(folder, true) / L"Drawer.json";
    const auto bytes = Json{{"version", version}, {"items", entries}}.dump();
    require(bytes.size() <= (1u << 20), drawerError);
    saveBytes(p.wstring(), bytes.data(), bytes.size(), plainFile(p));
}
} // namespace win
