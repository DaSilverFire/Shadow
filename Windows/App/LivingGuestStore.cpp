#include "LivingGuestStore.hpp"
#include "ProfileRoot.hpp"
#include "UpdatePackage.hpp"
#include <shlobj.h>

namespace win {
namespace {
using updates::Handle;
using updates::Path;
using exchange::require;
constexpr char unsafe[] = "The private visitor folder is unavailable. Your original pet file is unchanged.";
constexpr char missing[] = "This saved visitor is missing or changed. Invite the original pet again.";

Path home(const wstring &directory) {
    if (!directory.empty()) return Path(directory);
    PWSTR app = nullptr;
    require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &app)) && app, unsafe);
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> memory(app, CoTaskMemFree);
    return Path(app) / SHADOW_DATA_FOLDER;
}

// Hold each directory without delete sharing until the operation finishes.
// Inspect the component itself, before using it as a parent of another path.
struct Folder {
    vector<Handle> parents;
    Path recipe, receipt;
    Folder(const wstring &token, const wstring &directory, bool create) {
        require(LivingGuestStore::valid(token), missing);
        const Path base = home(directory);
        require(base.is_absolute() && base != base.root_path() && base.root_name().native().size() == 2 &&
                base.native().find(L'\0') == wstring::npos, unsafe);
        const auto drive = GetDriveTypeW(base.root_path().c_str());
        require(drive == DRIVE_FIXED || drive == DRIVE_REMOVABLE || drive == DRIVE_RAMDISK, unsafe);
        const Path guest = base / L"Visitors";
        Path path = base.root_path();
        for (const auto &part : guest.relative_path()) {
            const auto &s = part.native();
            require(!s.empty() && s.back() != L'.' && s.back() != L' ' &&
                        s.find_first_of(L":*?<>|\"") == wstring::npos, unsafe);
            path /= part;
            if (create && (path == base || path == guest))
                require(CreateDirectoryW(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS, unsafe);
            auto &h = parents.emplace_back(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr));
            BY_HANDLE_FILE_INFORMATION info{};
            require(h && GetFileType(h.h) == FILE_TYPE_DISK && GetFileInformationByHandle(h.h, &info) &&
                    (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
                        == FILE_ATTRIBUTE_DIRECTORY, unsafe);
        }
        recipe = path / (token + L".shadowpet");
        receipt = path / (token + L".visitor");
    }
};

struct File {
    Handle h;
    BY_HANDLE_FILE_INFORMATION info{};
    File(const Path &path, bool removing, size_t limit = exchange::limit)
        : h(CreateFileW(path.c_str(), GENERIC_READ | (removing ? DELETE : 0), FILE_SHARE_READ,
                        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)) {
        require(h && GetFileType(h.h) == FILE_TYPE_DISK && GetFileInformationByHandle(h.h, &info) &&
                !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                info.nNumberOfLinks == 1 && !info.nFileSizeHigh && info.nFileSizeLow &&
                info.nFileSizeLow <= limit, missing);
    }
    std::string bytes() const {
        std::string text(info.nFileSizeLow, '\0');
        DWORD n = 0;
        require(ReadFile(h.h, text.data(), info.nFileSizeLow, &n, nullptr) && n == text.size(), missing);
        return text;
    }
    // Bind the copy to this one name, file identity and exact encoded bytes.
    // No value in the receipt is ever interpreted as a path or a command.
    std::string prefix(const wstring &token) const {
        return "Shadow visitor 1 " + narrow(token) + " " + std::to_string(info.dwVolumeSerialNumber) +
               " " + std::to_string(info.nFileIndexHigh) + " " + std::to_string(info.nFileIndexLow) + " ";
    }
    bool matches(const wstring &token, const std::string &stamp) const {
        const auto id = prefix(token);
        return stamp.size() == id.size() + 64 && stamp.starts_with(id) &&
               updates::bytesDigest(bytes()) == stamp.substr(id.size());
    }
    bool dispose(bool remove = true) {
        FILE_DISPOSITION_INFO change{BOOLEAN(remove)};
        return SetFileInformationByHandle(h.h, FileDispositionInfo, &change, sizeof change) != FALSE;
    }
};
} // namespace

bool LivingGuestStore::valid(const wstring &token) {
    if (token.size() != 43 || !token.starts_with(L"custom-")) return false;
    bool nonzero = false;
    for (size_t i = 0; i < 36; ++i) {
        const auto ch = token[i + 7];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (ch != L'-') return false;
        } else {
            if (!((ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'F') ||
                  (ch >= L'a' && ch <= L'f'))) return false;
            nonzero |= ch != L'0';
        }
    }
    return nonzero;
}

wstring LivingGuestStore::keep(const PetDraft &draft, const wstring &directory) {
    const auto token = Prefs::newId();
    const Folder files(token, directory, true);
    exchange::write(files.recipe.wstring(), draft.profile, draft.mesh, false);
    std::string stamp;
    try {
        File copy(files.recipe, false);
        stamp = copy.prefix(token) + updates::bytesDigest(copy.bytes());
        const auto checked = exchange::read(files.recipe.wstring(), SCSpeciesCat);
        require(checked.pet && checked.profile.base == draft.profile.base &&
                    bool(checked.mesh) == bool(draft.mesh), missing);
        exchange::saveBytes(files.receipt.wstring(), stamp.data(), stamp.size(), false);
    } catch (...) {
        // A failed validation or receipt write must not orphan a guest.
        // Remove only the same single-link file that we just inspected.
        try {
            File copy(files.recipe, true);
            if (!stamp.empty() && copy.matches(token, stamp)) copy.dispose();
        } catch (...) {}
        throw;
    }
    return token;
}

PetDraft LivingGuestStore::open(const wstring &token, const wstring &directory) {
    const Folder files(token, directory, false);
    File receipt(files.receipt, false, 256), copy(files.recipe, false);
    require(copy.matches(token, receipt.bytes()), missing);
    return exchange::read(files.recipe.wstring(), SCSpeciesCat);
}

bool LivingGuestStore::remove(const wstring &token, const wstring &directory) {
    try {
        const Folder files(token, directory, false);
        File receipt(files.receipt, true, 256), copy(files.recipe, true);
        if (!copy.matches(token, receipt.bytes()) || !copy.dispose()) return false;
        if (receipt.dispose()) return true;
        copy.dispose(false);
    } catch (const std::exception &) {}
    return false;
}
} // namespace win
