#include "PetSupply.hpp"
#include "Pets.hpp"
#include "../ThirdParty/nlohmann/json.hpp"
#include <shlobj.h>

namespace win {
namespace {
using namespace updates;
constexpr char damagedPet[] = "This pet didn’t pass verification. Try again or choose a matching pack.";
constexpr char wrongPack[] = "Choose the matching Shadow pets pack for version " SHADOW_VERSION ".";
constexpr char invalidIndex[] = "The built-in pet catalog is damaged.";
constexpr char protectedPet[] = "This pet is in use or its folder is unavailable.";
Path location() {
    PWSTR root{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &root)))
        return {};
    const auto folder = Path(root) / L"Shadow" / L"Companions";
    CoTaskMemFree(root);
    return folder;
}
// Reject junctions for both Shadow and Companions, even if the file itself looks regular.
void folder(const Path &p, bool create) {
    require(!p.empty() && p.is_absolute() && p.root_name().native().size() == 2 && p != p.root_path(),
            protectedPet);
    for (const auto &part : {p.parent_path(), p}) {
        if (create && GetFileAttributesW(part.c_str()) == INVALID_FILE_ATTRIBUTES)
            require(CreateDirectoryW(part.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS,
                    protectedPet);
        require(isPlain(part, true), protectedPet);
    }
}
Handle openPack(const Path &p, uint64_t expected) {
    require(p.is_absolute() && p.root_name().native().size() == 2 && expected > 8, wrongPack);
    Handle h(CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    std::array<char, 8> header{};
    DWORD bytes{};
    require(h && GetFileType(h.h) == FILE_TYPE_DISK && GetFileInformationByHandle(h.h, &info) &&
                !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                info.nFileSizeHigh == 0 && info.nFileSizeLow == expected &&
                ReadFile(h.h, header.data(), 8, &bytes, nullptr) && bytes == 8 &&
                !memcmp(header.data(), "SHDWLIB1", 8),
            wrongPack);
    return h;
}
} // namespace

wstring PetSupply::filename() {
    return wide("Shadow-Pets-" SHADOW_VERSION ".shadowpack");
}
void PetSupply::loadIndex(Resource r) {
    using namespace updates;
    require(r && r.size <= 1024 * 1024, invalidIndex);
    const auto doc = nlohmann::json::parse(r.data, r.data + r.size);
    total = doc.at("size").get<uint64_t>();
    const auto &rows = doc.at("pets");
    require(doc.at("format") == 1 && doc.at("version") == SHADOW_VERSION &&
                doc.at("filename") == narrow(filename()) && rows.is_array() && rows.size() <= 512 &&
                total >= 8 && total <= 1500000000,
            invalidIndex);
    uint64_t cursor = 8;
    std::set<wstring> known;
    for (const auto &row : rows) {
        const auto name = row.at("name").get<std::string>();
        const auto species = row.at("species").get<unsigned>();
        require(!name.empty() && name.size() <= 31 &&
                    name.find_first_not_of(
                        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") ==
                        string::npos &&
                    !std::isdigit((unsigned char)name.front()) && species < SCSpeciesCount,
                invalidIndex);
        PetEntry e;
        e.name = wide(name.c_str());
        e.family = SCSpecies(species);
        e.key = e.name;
        // Resource identifiers come from ASCII names in the shared catalog.
        // Match the packer independently of the user's Windows locale.
        for (auto &c : e.key)
            if (c >= L'a' && c <= L'z')
                c -= L'a' - L'A';
        require(known.insert(e.key).second, invalidIndex);
        e.key = L"PET" + std::to_wstring(species) + L"_" + e.key;
        e.included = row.at("included").get<bool>();
        e.length = row.at("length").get<uint64_t>();
        e.hash = row.at("sha256").get<string>();
        e.face = Resource::find(e.key.c_str(), L"FACE");
        e.model = Resource::find(e.key.c_str(), L"CAT");
        e.motion = Resource::find(e.key.c_str(), L"ACTOR");
        require(e.face && e.length >= 128 && e.length <= (32u << 20) && e.hash.size() == 64 &&
                    e.hash.find_first_not_of("0123456789abcdef") == string::npos &&
                    bool(e.model) == e.included,
                invalidIndex);
        if (e.included) {
            require(!row.contains("offset") && e.model.size == e.length, invalidIndex);
        } else {
            e.offset = row.at("offset").get<uint64_t>();
            require(e.offset == cursor && e.length <= total - cursor, invalidIndex);
            cursor += e.length;
        }
        catalog.push_back(std::move(e));
    }
    require(cursor == total, invalidIndex);
    for (auto family : families) {
        auto entry = find(speciesInfo(family).favorite);
        require(entry && entry->family == family && (entry->model || entry->motion), invalidIndex);
    }
}
PetSupply::PetSupply(Path root) : directory(root.empty() ? location() : std::move(root)) {
    try {
        loadIndex(Resource::find(L"LIBRARY", L"PETLIST"));
    } catch (...) {
        catalog.clear();
        total = 0;
        return; // A development build can still have embedded starter resources.
    }
}
const PetEntry *PetSupply::find(const wstring &name) const {
    for (const auto &e : catalog)
        if (e.name == name)
            return &e;
    return nullptr;
}
bool PetSupply::ready(const wstring &name) const {
    const auto *e = find(name);
    if (!e)
        return false;
    if (e->included)
        return true;
    // Only inspect the body being requested. Looking up one pet or opening
    // a recipe must not hash the whole 262 MB collection at startup.
    {
        std::lock_guard hold(mutex);
        if (inspected.contains(name))
            return installed.contains(name);
    }
    bool valid = false;
    if (!directory.empty() && updates::isPlain(destination(*e), false)) {
        try {
            local(*e);
            valid = true;
        } catch (const std::exception &) {
            // A damaged copy can be restored from the catalog.
        }
    }
    std::lock_guard hold(mutex);
    // An installation or removal that completed during this read wins.
    if (inspected.insert(name).second && valid)
        installed.insert(name);
    return installed.contains(name);
}
PetSupply::Path PetSupply::destination(const PetEntry &e) const {
    return directory / (e.name + L".cat");
}
PetSupply::Path PetSupply::adjacent() const {
    const auto file = Path(folderOf(thisFile())) / filename();
    if (!updates::isPlain(file, false))
        return {};
    try {
        validate(file);
        return file;
    } catch (const std::exception &) {
        return {};
    }
}
void PetSupply::validate(const Path &path) const {
    openPack(path, total);
}
void PetSupply::check(const PetEntry &item, const std::string &data) {
    updates::require(data.size() == item.length && data.starts_with("SHDWPACK") &&
                         updates::bytesDigest(data) == item.hash,
                     damagedPet);
}
std::string PetSupply::local(const PetEntry &e) const {
    folder(directory, false);
    auto bytes = updates::readText(destination(e), e.length);
    check(e, bytes);
    return bytes;
}
std::string PetSupply::slice(const wstring &name, const Path &path) const {
    const auto *item = find(name);
    updates::require(item && !item->included, invalidIndex);
    auto file = openPack(path, total);
    LARGE_INTEGER pos{};
    pos.QuadPart = item->offset;
    std::string buffer(size_t(item->length), '\0');
    DWORD got{};
    updates::require(SetFilePointerEx(file.h, pos, nullptr, FILE_BEGIN) &&
                         ReadFile(file.h, buffer.data(), DWORD(buffer.size()), &got, nullptr) &&
                         got == buffer.size(),
                     wrongPack);
    check(*item, buffer);
    return buffer;
}
void PetSupply::install(const wstring &name, const std::string &data, const updates::Work &work) {
    using namespace updates;
    const auto *item = find(name);
    require(item && !item->included, invalidIndex);
    work.check();
    check(*item, data);
    {
        std::unique_ptr<SCModel, decltype(&sc_model_close)> candidate(
            sc_model_load(data.data(), data.size()), sc_model_close);
        require(candidate && sc_model_species(candidate.get()) == item->family &&
                    wide(sc_model_mesh(candidate.get()).name) == item->name,
                damagedPet);
    }
    work.check();
    {
        std::lock_guard hold(mutex);
        folder(directory, true);
        const Path dst = destination(*item), tmp = directory / (freshId() + L".part");
        require(GetFileAttributesW(dst.c_str()) == INVALID_FILE_ATTRIBUTES || isPlain(dst, false),
                protectedPet);
        Handle h(CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                             nullptr));
        require(bool(h), protectedPet);
        try {
            DWORD n = 0;
            require(WriteFile(h.h, data.data(), DWORD(data.size()), &n, nullptr) && n == data.size() &&
                        FlushFileBuffers(h.h),
                    protectedPet);
            h.close();
            work.check();
            require(MoveFileExW(tmp.c_str(), dst.c_str(),
                                MOVEFILE_WRITE_THROUGH | MOVEFILE_REPLACE_EXISTING),
                    protectedPet);
        } catch (...) {
            h.close();
            DeleteFileW(tmp.c_str());
            throw;
        }
        inspected.insert(name);
        installed.insert(name);
    }
    CatFile::invalidate(name);
}
void PetSupply::acquire(const wstring &name, const Path &pack, const updates::Work &work,
                        const Progress &progress) {
    const auto *item = find(name);
    updates::require(item && !item->included, invalidIndex);
    work.check();
    std::string data;
    if (!pack.empty()) {
        data = slice(name, pack);
    } else {
        data.reserve(size_t(item->length));
        updates::getPet({item->offset, item->length, total}, work, [&](const uint8_t *p, size_t n) {
            data.append(reinterpret_cast<const char *>(p), n);
            progress(.94 * data.size() / item->length);
        });
    }
    install(name, data, work);
    progress(1);
}
void PetSupply::remove(const wstring &name) {
    using namespace updates;
    const auto *item = find(name);
    require(item && !item->included && ready(name), protectedPet);
    {
        std::lock_guard hold(mutex);
        require(installed.contains(name), protectedPet);
        local(*item); // Never delete an unrelated file placed here after the last launch.
        require(DeleteFileW(destination(*item).c_str()), protectedPet);
        installed.erase(name);
    }
    CatFile::invalidate(name);
}
SCModel *PetSupply::load(const wstring &name, int links, bool motionOnly) {
    const auto *e = find(name);
    if (!e)
        return nullptr;
    if (e->included)
        return sc_model_load_actor(e->model.data, e->model.size, links);
    if (ready(name)) {
        std::string data;
        {
            std::lock_guard hold(mutex);
            if (installed.contains(name)) {
                try {
                    data = local(*e); // Verify the actual bytes being decoded, even on a cache hit.
                } catch (const std::exception &) {
                    installed.erase(name);
                }
            }
        }
        if (!data.empty())
            if (auto model = sc_model_load_actor(data.data(), data.size(), links))
                return model;
    }
    return motionOnly && e->motion ? sc_model_load_actor(e->motion.data, e->motion.size, links)
                                   : nullptr;
}

void PetDownloads::choosePack(const updates::Path &path) {
    updates::require(!busy(), "Finish or cancel the current transfer first.");
    if (!path.empty())
        PetSupply::shared().validate(path);
    pack = path;
    issue.clear();
}
void PetDownloads::start(vector<wstring> requested, bool select) {
    if (busy())
        return;
    auto &library = PetSupply::shared();
    std::erase_if(requested, [&](const auto &name) { return library.ready(name); });
    if (requested.empty())
        return;
    names = std::move(requested);
    selection = select ? names.front() : wstring{};
    issue.clear();
    work = std::make_shared<updates::Work>();
    try {
        job = std::async(std::launch::async, [items = names, path = pack, progress = work] {
            auto &supply = PetSupply::shared();
            const auto from = path.empty() ? supply.adjacent() : path;
            for (size_t i = 0; i < items.size(); ++i) {
                progress->check();
                supply.acquire(items[i], from, *progress, [&](double amount) {
                    progress->progress = int((double(i) + amount) * 10000);
                });
            }
        });
    } catch (const std::exception &) {
        issue = L"Couldn’t start the transfer. Try again.";
        selection.clear();
    }
}
void PetDownloads::cancel() {
    if (work)
        work->cancel = true;
    stay();
}
wstring PetDownloads::poll() {
    if (!busy() || job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return {};
    try {
        job.get();
        if (!work->cancel)
            return std::exchange(selection, {});
    } catch (const std::exception &e) {
        if (!work->cancel)
            issue = wide(e.what());
    }
    selection.clear();
    return {};
}
double PetDownloads::fraction() const {
    return busy() ? std::clamp(work->progress.load() / (10000. * names.size()), 0., 1.) : 0.;
}
wstring PetDownloads::current() const {
    return busy() ? names[std::min(names.size() - 1, size_t(work->progress / 10000))] : wstring{};
}
} // namespace win
