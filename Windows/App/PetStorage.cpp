#include "ProfileRoot.hpp"
#include "PetFiles.hpp"
#include "PetSupply.hpp"
#include <shlobj.h>
#include <filesystem>
#include <cwctype>

namespace win::exchange {
namespace {
using Path = std::filesystem::path;
struct File {
    HANDLE h;
    ~File() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};
bool regular(HANDLE h) {
    BY_HANDLE_FILE_INFORMATION info{};
    return h != INVALID_HANDLE_VALUE && GetFileType(h) == FILE_TYPE_DISK && GetFileInformationByHandle(h, &info) &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}
Path library(const wstring &id, const wstring &folder, bool create) {
    // Validate even registry keys. No component of the path is read from
    // a portable file, and no source asset is ever used as a storage target.
    require(id.size() == 43 && id.starts_with(L"custom-"), profile);
    for (size_t i = 0; i < 36; ++i)
        require((i == 8 || i == 13 || i == 18 || i == 23) ? id[7 + i] == L'-' : !!std::iswxdigit(id[7 + i]), profile);
    Path base(folder);
    if (base.empty()) {
        PWSTR app = nullptr;
        require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &app)), storage);
        base = Path(app) / SHADOW_DATA_FOLDER / L"Models";
        CoTaskMemFree(app);
    }
    if (create) {
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        require(!ec, storage);
    }
    return base / (id.substr(7) + L".mesh");
}
} // namespace

std::string readBytes(const wstring &path) {
    const auto error = "Choose a readable regular file on this PC.";
    require(!path.empty() && !path.starts_with(L"\\\\") && !path.starts_with(L"//"), error);
    File f{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    require(regular(f.h), error);
    LARGE_INTEGER n{};
    require(GetFileSizeEx(f.h, &n) && n.QuadPart > 0 && n.QuadPart <= LONGLONG(limit), large);
    std::string result(size_t(n.QuadPart), '\0');
    DWORD got = 0;
    require(ReadFile(f.h, result.data(), DWORD(result.size()), &got, nullptr) && got == result.size(), error);
    return result;
}
void saveBytes(const wstring &path, const void *bytes, size_t size, bool replace) {
    require(size > 0 && size <= limit, large);
    const auto temp = (Path(path).parent_path() / (Prefs::newId() + L".tmp")).wstring();
    File f{CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
    require(f.h != INVALID_HANDLE_VALUE, storage);
    DWORD wrote = 0;
    const bool ok = WriteFile(f.h, bytes, DWORD(size), &wrote, nullptr) && wrote == size && FlushFileBuffers(f.h);
    CloseHandle(std::exchange(f.h, INVALID_HANDLE_VALUE));
    if (!ok || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0))) {
        DeleteFileW(temp.c_str());
        throw std::runtime_error(storage);
    }
}
void store(const wstring &id, const MeshRef &mesh, const wstring &directory) {
    require(bool(mesh), geometry);
    const auto data = encodeMesh(*mesh);
    saveBytes(library(id, directory, true).wstring(), data.data(), data.size(), false);
}
MeshRef stored(const wstring &id, const wstring &directory) {
    try {
        return decodeMesh(readBytes(library(id, directory, false).wstring()));
    } catch (const std::exception &) {
        throw std::runtime_error("The saved model is missing or damaged. Import the original file again.");
    }
}
void forget(const wstring &id, const wstring &directory) {
    try {
        const auto path = library(id, directory, false);
        const auto attr = GetFileAttributesW(path.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            DeleteFileW(path.c_str());
    } catch (const std::exception &) {
        // Never use a malformed identifier as a file path.
    }
}
} // namespace win::exchange

namespace win {
namespace {
// sc_model_actor opens a disk path on Mac. Windows templates also live in
// executable resources. Clone only the motion guide, never mutate a shared rig.
std::shared_ptr<SCModel> actorFor(SCSpecies family, const wstring &name, int tail) {
    const auto *f = CatFile::named(name);
    exchange::require(f && f->name == name && f->family == family && tail >= 0 && tail <= 12, exchange::rig);
    auto &library = PetSupply::shared();
    SCModel *loaded = library.find(name) ? library.load(name, tail, true) :
                      f->inside ? sc_model_load_actor(f->inside.data, f->inside.size, tail) :
                                  sc_model_actor(narrow(f->path).c_str(), tail);
    std::shared_ptr<SCModel> actor(loaded, sc_model_close);
    exchange::require(actor && sc_model_species(actor.get()) == family && sc_tail_joints(actor.get()) == tail, exchange::rig);
    return actor;
}
} // namespace

CatRef customized(const CatRef &c, const Profile &profile, const MeshRef &mesh) {
    using namespace exchange;
    require(c && bool(profile.fit) == bool(mesh), rig);
    const auto movement = profile.movement.value_or(c->family);
    require(size_t(movement) < std::size(families), rig);
    std::shared_ptr<const BoundMesh> bound;
    if (mesh) {
        if (c->imported && c->imported->source == mesh && c->imported->fit == *profile.fit)
            bound = c->imported;
        else
            bound = std::make_shared<BoundMesh>(mesh, *profile.fit, c->model);
    }
    std::shared_ptr<SCModel> actor;
    const auto tail = bound ? bound->tail : sc_tail_joints(c->model);
    if (movement != c->family || tail != sc_tail_joints(c->model)) {
        if (c->actor && c->movement() == movement && sc_tail_joints(c->actor.get()) == tail)
            actor = c->actor;
        else
            actor = actorFor(movement, movement == c->family ? c->name : speciesInfo(movement).favorite, tail);
    }
    Finish finish = mesh ? Finish{} : profile.finish;
    if (movement != c->family)
        finish.wearMeme(nullptr);
    if (c->actor == actor && c->imported == bound && c->modelId.empty() && sameActions(c->animations, profile.animations))
        return dressed(c, finish);
    auto next = std::make_shared<Cat>(*c);
    next->authored.reset();
    next->actor = actor;
    next->animations = profile.animations;
    next->authored = animate(next->motion(), next->animations);
    next->imported = bound;
    next->modelId.clear();
    next->serial = next->body = Cat::another();
    next->paleLine = !bound && next->painted;
    next->finish = {};
    next->trim = {};
    return dressed(next, finish);
}

CatRef forProfile(const CatRef &base, const Profile &p, const wstring &id, const wstring &directory) {
    if (!base)
        return {};
    if (!p.fit && !p.movement && !p.animations && !base->animations && !base->actor && !base->imported && base->modelId.empty())
        return dressed(base, p.finish);
    if (p.fit && base->modelId == id && sameActions(p.animations, base->animations) && (!base->imported || (base->imported->fit == *p.fit && base->movement() == p.movement.value_or(base->family))))
        return base;
    try {
        if (!p.fit)
            return customized(base, p, {});
        const auto source = base->modelId == id && base->imported ? base->imported->source : exchange::stored(id, directory);
        auto next = std::make_shared<Cat>(*customized(base, p, source));
        next->modelId = id;
        return next;
    } catch (const std::exception &) {
        // A deleted/corrupt library item should never break cursor restoration.
        // The editor reports the missing source. Avoid reopening it each frame.
        if (const auto file = CatFile::named(base->name))
            if (const auto original = file->open()) {
                auto fallback = std::make_shared<Cat>(*original);
                fallback->modelId = id;
                return fallback;
            }
        return base;
    }
}
} // namespace win
