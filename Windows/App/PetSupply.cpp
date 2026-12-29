#include "ProfileRoot.hpp"
#include "PetSupply.hpp"
#include "Pets.hpp"
#include "PriorBodies.hpp"
#include "../ThirdParty/nlohmann/json.hpp"
#include <shlobj.h>

namespace win {
namespace {
using namespace updates;
constexpr char damagedPet[] = "This pet didn’t pass verification. Try again or choose a matching pack.";
#ifdef SHADOW_ROOM_PREVIEW
constexpr char wrongPack[] = "This preview works offline. Place Shadow-Pets-" SHADOW_PET_VERSION
                             ".shadowpack beside the preview EXE or use Choose pack in Pet library.";
#else
constexpr char wrongPack[] = "Choose the matching Shadow pets pack for version " SHADOW_PET_VERSION ".";
#endif
constexpr char invalidIndex[] = "The built-in pet catalog is damaged.";
constexpr char protectedPet[] = "This pet is in use or its folder is unavailable.";
Path location() {
    PWSTR root{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &root)))
        return {};
    const auto folder = Path(root) / SHADOW_DATA_FOLDER / L"Companions";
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
    return wide("Shadow-Pets-" SHADOW_PET_VERSION ".shadowpack");
}
void PetSupply::loadIndex(Resource r) {
    using namespace updates;
    require(r && r.size <= 1024 * 1024, invalidIndex);
    const auto doc = nlohmann::json::parse(r.data, r.data + r.size);
    total = doc.at("size").get<uint64_t>();
    const auto &rows = doc.at("pets");
    require(doc.at("format") == 1 && doc.at("version") == SHADOW_PET_VERSION &&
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
    // a recipe must not hash the whole collection at startup.
    {
        std::lock_guard hold(mutex);
        if (inspected.contains(name))
            return installed.contains(name);
    }
    bool valid = false, prior = false;
    if (!directory.empty() && updates::isPlain(destination(*e), false)) {
        try {
            local(*e, &prior);
            valid = true;
        } catch (const std::exception &) {
            // A damaged copy can be restored from the catalog.
        }
    }
    std::lock_guard hold(mutex);
    // An installation or removal that completed during this read wins.
    if (inspected.insert(name).second && valid) {
        installed.insert(name);
        if (prior)
            previous.insert(name);
    }
    return installed.contains(name);
}
bool PetSupply::updateAvailable(const wstring &name) const {
    if (!ready(name))
        return false;
    std::lock_guard hold(mutex);
    return previous.contains(name);
}
bool PetSupply::offered(const wstring &name) const {
    const auto *entry = find(name);
    return entry && !entry->included && (!ready(name) || updateAvailable(name));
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
std::string PetSupply::local(const PetEntry &e, bool *prior) const {
    folder(directory, false);
    const auto old = std::find_if(std::begin(previousBodies), std::end(previousBodies),
                                  [&](const PriorBody &row) { return e.name == row.name; });
    const bool changed = old != std::end(previousBodies) && old->sha256 != e.hash;
    auto bytes = updates::readText(destination(e), changed ? std::max(e.length, old->length) : e.length);
    const bool earlier = changed && bytes.size() == old->length && bytes.starts_with("SHDWPACK") &&
                         updates::bytesDigest(bytes) == old->sha256;
    if (!earlier)
        check(e, bytes);
    if (prior)
        *prior = earlier;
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
        previous.erase(name);
    }
    CatFile::invalidate(name);
}
void PetSupply::acquire(const wstring &name, const Path &pack, const updates::Work &work,
                        const Progress &progress) {
    const auto *item = find(name);
    updates::require(item && !item->included, invalidIndex);
    work.check();
#ifdef SHADOW_ROOM_PREVIEW
    // Keep the preview offline even for direct callers outside the batch queue.
    const auto archive = pack.empty() ? adjacent() : pack;
    updates::require(!archive.empty(), wrongPack);
    const auto data = slice(name, archive);
#else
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
#endif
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
        previous.erase(name);
    }
    CatFile::invalidate(name);
}
SCModel *PetSupply::load(const wstring &name, int links, bool motionOnly, bool *prior) {
    if (prior)
        *prior = false;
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
                    bool earlier = false;
                    data = local(*e, &earlier); // Always check the actual bytes on disk.
                    if (earlier)
                        previous.insert(name);
                    else
                        previous.erase(name);
                    if (prior)
                        *prior = earlier;
                } catch (const std::exception &) {
                    installed.erase(name);
                    previous.erase(name);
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

// A local pack has one sequential reader. At most two HTTPS ranges may be
// outstanding. All file verification and atomic commits go through PetSupply.
struct PetDownloads::Transfer {
    updates::Work stop;
    uint64_t expected = 0;
    std::atomic<uint64_t> received{0};
    std::atomic<size_t> completed{0}, active[2]{{0}, {SIZE_MAX}};

    void run(const vector<wstring> &items, const updates::Path &path) {
        auto &supply = PetSupply::shared();
        const auto from = path.empty() ? supply.adjacent() : path;
#ifdef SHADOW_ROOM_PREVIEW
        updates::require(!from.empty(), wrongPack);
#endif
        std::atomic<size_t> next{0};
        std::exception_ptr failure;
        const auto fetch = [&](int lane) {
            try {
                while (!stop.cancel) {
                    const size_t i = next++;
                    if (i >= items.size())
                        break;
                    active[lane] = i;
                    const auto &name = items[i];
                    const auto size = supply.find(name)->length;
                    uint64_t prior = 0;
                    const auto report = [&](double amount) {
                        const auto bytes = uint64_t(std::clamp(amount, 0., 1.) * size);
                        if (bytes > prior) {
                            received += bytes - prior;
                            prior = bytes;
                        }
                    };
                    if (supply.offered(name))
                        supply.acquire(name, from, stop, report);
                    report(1);
                    ++completed;
                }
            } catch (...) {
                // Only the worker that stopped the queue can set the error.
                // Join both workers before touching it or offering a retry.
                if (!stop.cancel.exchange(true))
                    failure = std::current_exception();
            }
            active[lane] = SIZE_MAX;
        };
        std::future<void> second;
        if (from.empty() && items.size() > 1)
            second = std::async(std::launch::async, fetch, 1);
        fetch(0);
        if (second.valid())
            second.get();
        if (failure)
            std::rethrow_exception(failure);
    }
};

void PetDownloads::choosePack(const updates::Path &path) {
    updates::require(!busy(), "Finish or cancel the current transfer first.");
    if (!path.empty())
        PetSupply::shared().validate(path);
    pack = path;
    issue.clear();
    notice.clear();
}
void PetDownloads::selectMode(bool on) {
    if (busy())
        return;
    editing = on;
    issue.clear();
    if (!on)
        picks.clear();
    notice.clear();
}
void PetDownloads::mark(const vector<wstring> &items, bool on) {
    if (!editing || busy())
        return;
    const auto &library = PetSupply::shared();
    for (const auto &name : items) {
        if (on && library.offered(name))
            picks.insert(name);
        else
            picks.erase(name);
    }
    notice.clear();
}
void PetDownloads::getSelected() {
    if (editing && !busy())
        start({picks.begin(), picks.end()}, false);
}
void PetDownloads::finishBatch() {
    // A cancellation can cross the final atomic rename. The verified library,
    // rather than the progress bar, decides what is still missing.
    picks.clear();
    for (const auto &name : names)
        if (PetSupply::shared().offered(name))
            picks.insert(name);
    editing = !picks.empty();
    if (!editing) {
        const auto added = names.size() - replacements.size();
        if (!added)
            notice = std::to_wstring(names.size()) + (names.size() == 1 ? L" pet updated" : L" pets updated");
        else if (replacements.empty())
            notice = std::to_wstring(added) + (added == 1 ? L" pet added" : L" pets added");
        else
            notice = std::to_wstring(added) + L" added, " + std::to_wstring(replacements.size()) + L" updated";
    } else if (issue.empty()) {
        const auto kept = names.size() - picks.size();
        notice = kept ? L"Kept " + std::to_wstring(kept) + L" installed" : L"Download cancelled";
    }
}
void PetDownloads::start(vector<wstring> requested, bool select, bool refresh) {
    if (busy())
        return;
    auto &library = PetSupply::shared();
    std::set<wstring> seen;
    std::erase_if(requested, [&](const auto &name) {
        return !seen.insert(name).second || !library.find(name) ||
               (refresh ? !library.updateAvailable(name)
                        : select ? library.ready(name) : !library.offered(name));
    });
    issue.clear();
    notice.clear();
    if (!select && !refresh) {
        picks.clear();
        editing = false;
    }
    if (requested.empty())
        return;
    names = std::move(requested);
    replacements.clear();
    for (const auto &name : names)
        if (library.updateAvailable(name))
            replacements.insert(name);
    refreshing = refresh;
    batch = !select && !refresh;
    cancelling = false;
    selection = select && !refresh ? names.front() : wstring{};
    try {
        work = std::make_shared<Transfer>();
        for (const auto &name : names)
            work->expected += library.find(name)->length;
        job = std::async(std::launch::async, [items = names, path = pack, progress = work] {
            progress->run(items, path);
        });
    } catch (const std::exception &) {
        issue = L"Couldn’t start the transfer. Try again.";
        if (batch)
            finishBatch();
        selection.clear();
    }
}
void PetDownloads::cancel() {
    if (busy()) {
        cancelling = true;
        work->stop.cancel = true;
    }
    stay();
}
wstring PetDownloads::poll() {
    if (!busy() || job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return {};
    try {
        job.get();
        if (refreshing) {
            for (const auto &name : names)
                if (!PetSupply::shared().offered(name))
                    picks.erase(name);
            if (!cancelling)
                notice = names.front() + L" updated";
            return {};
        }
        if (!batch) {
            // A missing look can be installed from the editor while a
            // previous, unsent library selection is still being kept.
            for (const auto &name : names)
                picks.erase(name);
            if (picks.empty())
                editing = false;
        }
        if (!batch && !cancelling)
            return std::exchange(selection, {});
    } catch (const std::exception &e) {
        if (!cancelling)
            issue = wide(e.what());
    }
    if (batch)
        finishBatch();
    selection.clear();
    return {};
}
double PetDownloads::fraction() const {
    return busy() ? double(work->received.load()) / work->expected : 0.;
}
size_t PetDownloads::completed() const {
    return busy() ? work->completed.load() : 0;
}
wstring PetDownloads::current() const {
    if (!busy())
        return {};
    const auto first = std::min(work->active[0].load(), work->active[1].load());
    return names[std::min(names.size() - 1, first)];
}
} // namespace win
