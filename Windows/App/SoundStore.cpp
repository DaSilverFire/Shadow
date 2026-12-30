// The sound library is a separate local document. Designs, Lookbook entries
// and shared .shadowpet files never carry audio paths or sound settings.
#include "SoundLibrary.hpp"
#include "PetFiles.hpp"
#include "PetJson.hpp"
#include "UpdatePackage.hpp"

namespace win::sounds {
namespace {
using updates::Path;
using exchange::Json;
constexpr auto unreadable = "Shadow couldn’t read the sound library. Your files are unchanged.";
constexpr auto failed = "Couldn’t save this sound. Check the folder and free space.";
constexpr size_t limit = 4 * 1024 * 1024;
void test(bool value) {
    if (!value) throw std::runtime_error(failed);
}
bool missing(const Path &p) {
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    test(GetLastError() == ERROR_PATH_NOT_FOUND || GetLastError() == ERROR_FILE_NOT_FOUND);
    return true;
}
bool folder(const Path &root, bool create) {
    test(root.is_absolute() && root.root_name().native().size() == 2 && root != root.root_path());
    const auto drive = GetDriveTypeW(root.root_path().c_str());
    test(drive == DRIVE_FIXED || drive == DRIVE_REMOVABLE);
    for (const Path &p : {root.parent_path(), root}) {
        if (missing(p)) {
            if (!create) return false;
            test(CreateDirectoryW(p.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS);
        }
        test(updates::isPlain(p, true));
    }
    return true;
}
wstring label(wstring value) {
    const auto pos = value.find_last_of(L"\\/:");
    if (pos != wstring::npos) value.erase(0, pos + 1);
    for (auto &c : value)
        if (c < 32 || (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069)) c = L' ';
    if (value.size() > 160) {
        value.resize(160);
        if (IS_HIGH_SURROGATE(value.back())) value.pop_back();
    }
    return value.empty() ? L"Custom sound" : value;
}
bool valid(const std::string &id) {
    return id.size() == 64 && id.find_first_not_of("0123456789abcdef") == std::string::npos;
}
Path waveFile(const Path &root, const std::string &hash) {
    test(valid(hash));
    return root / (hash + ".wav");
}
bool sameWave(const Path &p, const std::string &id) {
    return updates::isPlain(p, false) && updates::bytesDigest(updates::readText(p, maxWave)) == id;
}
void discard(const Path &root, const std::string &id) noexcept {
    try {
        const Path path = waveFile(root, id);
        if (folder(root, false) && sameWave(path, id)) DeleteFileW(path.c_str());
    } catch (...) {
        // Unexpected or user-modified files are left in place.
    }
}
} // namespace

Library::Library(wstring dir) : directory(std::move(dir)) {
    try {
        const Path root(directory), index = root / L"Library.json";
        if (folder(root, false) && !missing(index)) {
            test(updates::isPlain(index, false));
            const auto bytes = updates::readText(index, limit);
            const auto data = exchange::parse(bytes);
            test(data.size() == 2 && exchange::integer(data.at("version")) == 1);
            const auto &rows = exchange::list(data, "entries");
            test(rows.size() <= 16384);
            for (const auto &v : rows) {
                test(v.is_array() && v.size() == 5);
                const auto who = wide(exchange::word(v[0], 512).c_str());
                const Cue cue{exchange::integer(v[1])};
                const Setting entry{exchange::integer(v[2], 100), exchange::word(v[3], 64),
                                    wide(exchange::word(v[4], 640).c_str())};
                test(who.size() <= 128 && cue.valid() && entry.name.size() <= 160 &&
                     (entry.clip.empty() ? entry.name.empty() : valid(entry.clip) && label(entry.name) == entry.name) &&
                     catalog.emplace(Key{who, cue.id}, entry).second);
            }
            snapshot = updates::bytesDigest(bytes);
        }
        loaded = true;
    } catch (...) {
        catalog.clear(); // Never rewrite an unknown or damaged index as an empty one.
    }
}

bool Library::has(const wstring &who, Cue cue) const {
    const std::lock_guard hold(lock);
    return catalog.contains({who, cue.id});
}
Setting Library::resolved(const wstring &who, Cue cue) const {
    const std::lock_guard hold(lock);
    auto it = catalog.find({who, cue.id});
    if (it == catalog.end() && !who.empty()) it = catalog.find({{}, cue.id});
    return it == catalog.end() ? Setting{} : it->second;
}
Playback Library::playback(const wstring &who, Cue cue, bool showWaveform) {
    if (!cue.valid()) return {0, {}};
    const std::lock_guard hold(lock);
    const auto value = resolved(who, cue);
    const auto &id = value.clip;
    Playback result{value.percent / 100., {}};
    if (id.empty() || (!value.percent && !showWaveform)) return result;
    auto found = cache.find(id);
    if (found == cache.end()) {
        Audio audio;
        try {
            const Path root(directory), path = waveFile(root, id);
            test(folder(root, false) && updates::isPlain(path, false));
            auto bytes = updates::readText(path, maxWave);
            test(updates::bytesDigest(bytes) == id);
            audio = std::make_shared<const Samples>(unpack(bytes));
        } catch (...) {
            // An unavailable replacement falls back to the built-in sound at the saved gain.
        }
        if (cache.size() >= 8) {
            const auto oldest = std::min_element(cache.begin(), cache.end(), [](const auto &a, const auto &b) {
                return a.second.access < b.second.access;
            });
            cache.erase(oldest);
        }
        found = cache.emplace(id, Cached{std::move(audio), 0}).first;
    }
    found->second.access = ++use;
    result.custom = found->second.audio;
    return result;
}
bool Library::used(const std::string &id) const {
    return std::any_of(catalog.begin(), catalog.end(), [&](const auto &kv) { return kv.second.clip == id; });
}

void Library::edit(const wstring &owner, Cue cue, const Setting *value) {
    if (!loaded) throw std::runtime_error(unreadable);
    test(owner.size() <= 128 && owner.find(L'\0') == wstring::npos && cue.valid());
    auto next = catalog;
    const Key key{owner, cue.id};
    if (value) next[key] = *value;
    else next.erase(key);
    if (catalog == next) return;
    const std::string old = has(owner, cue) ? catalog.at(key).clip : "";
    test(next.size() <= 16384);
    Json rows = Json::array();
    for (const auto &[k, v] : next)
        rows.push_back(Json::array({narrow(k.first), k.second, v.percent, v.clip, narrow(v.name)}));
    const auto json = Json{{"version", 1}, {"entries", std::move(rows)}}.dump();
    test(json.size() <= limit);
    const Path root(directory), index = root / L"Library.json";
    folder(root, true);
    // Protect an index changed by another process or restored from backup.
    if (missing(index) ? !snapshot.empty() :
        (!updates::isPlain(index, false) || snapshot != updates::bytesDigest(updates::readText(index, limit))))
        throw std::runtime_error("The sound library changed. Reopen Shadow to load it.");
    auto digest = updates::bytesDigest(json);
    exchange::saveBytes(index.wstring(), json.data(), json.size(), !snapshot.empty());
    catalog.swap(next);
    snapshot.swap(digest);
    ++changes;
    if (!old.empty() && !used(old)) {
        cache.erase(old);
        discard(root, old);
    }
}
void Library::volume(const wstring &owner, Cue cue, int percent) {
    const std::lock_guard hold(lock);
    test(percent >= 0 && percent <= 100);
    auto value = resolved(owner, cue);
    value.percent = percent;
    edit(owner, cue, &value);
}
void Library::original(const wstring &owner, Cue cue) {
    const std::lock_guard hold(lock);
    const Setting builtIn{resolved(owner, cue).percent, {}, {}};
    edit(owner, cue, &builtIn);
}
void Library::reset(const wstring &owner, Cue cue) {
    const std::lock_guard hold(lock);
    edit(owner, cue, nullptr);
}

void Library::replace(const wstring &owner, Cue cue, const Samples &samples, const wstring &leaf) {
    const std::lock_guard hold(lock);
    if (!loaded) throw std::runtime_error(unreadable);
    test(cue.valid());
    const auto data = wave(samples);
    auto value = resolved(owner, cue);
    value.clip = updates::bytesDigest(data);
    value.name = label(leaf);
    const Path root(directory), path = waveFile(root, value.clip);
    folder(root, true);
    const bool create = missing(path);
    if (create) exchange::saveBytes(path.wstring(), data.data(), data.size(), false);
    try {
        test(sameWave(path, value.clip));
        edit(owner, cue, &value);
        cache.erase(value.clip);
    } catch (...) {
        if (create && !used(value.clip)) discard(root, value.clip);
        throw;
    }
}
} // namespace win::sounds
