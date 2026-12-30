#pragma once
// The installer and app agree on the exact per-user shortcut. Never follow,
// rewrite or remove a shortcut that points to another executable.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <filesystem>
#include <string>
#include <utility>

namespace shadowSetup {
using Path = std::filesystem::path;
inline Path known(REFKNOWNFOLDERID id) {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &folder))) return {};
    Path result(folder);
    CoTaskMemFree(folder);
    return result;
}
inline bool same(const Path &a, const Path &b) {
    return !a.empty() && !b.empty() && CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}
inline bool plain(const Path &p, bool dir) {
    const auto a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_REPARSE_POINT) &&
           bool(a & FILE_ATTRIBUTE_DIRECTORY) == dir;
}
inline bool local(const Path &p) {
    if (!p.is_absolute() || p.root_name().native().size() != 2 ||
        p.native().find(L':', 2) != std::wstring::npos) return false;
    const auto drive = GetDriveTypeW(p.root_path().c_str());
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE) return false;
    for (auto part = p; part != part.root_path(); part = part.parent_path()) {
        if (part.filename() == L".." || part.filename() == L".") return false;
        const auto a = GetFileAttributesW(part.c_str());
        if (a == INVALID_FILE_ATTRIBUTES) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND) return false;
        } else if (a & FILE_ATTRIBUTE_REPARSE_POINT) return false;
    }
    return true;
}
struct Link {
    IShellLinkW *shell = nullptr;
    IPersistFile *file = nullptr;
    Link() {
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shell))))
            shell->QueryInterface(IID_PPV_ARGS(&file));
    }
    Link(const Link &) = delete;
    ~Link() {
        if (file) file->Release();
        if (shell) shell->Release();
    }
    bool matches(const Path &where, const Path &target, const wchar_t *args) const {
        if (!file || !plain(where, false) || FAILED(file->Load(where.c_str(), STGM_READ))) return false;
        wchar_t path[2048]{}, command[2048]{};
        return SUCCEEDED(shell->GetPath(path, 2048, nullptr, SLGP_RAWPATH)) &&
               SUCCEEDED(shell->GetArguments(command, 2048)) && same(target, path) && !wcscmp(args, command);
    }
    bool write(const Path &where, const Path &target, const wchar_t *args, const wchar_t *title) const {
        return file && SUCCEEDED(shell->SetPath(target.c_str())) &&
               SUCCEEDED(shell->SetArguments(args)) && SUCCEEDED(shell->SetWorkingDirectory(target.parent_path().c_str())) &&
               SUCCEEDED(shell->SetDescription(title)) && SUCCEEDED(shell->SetIconLocation(target.c_str(), 0)) &&
               SUCCEEDED(file->Save(where.c_str(), TRUE));
    }
};
struct UserLinks {
    Path program, start, login;
    static UserLinks of(const Path &localBase, const Path &menu, const Path &startup,
                        const std::wstring &name, const std::wstring &exe) {
        return {localBase / L"Programs" / name / exe, menu / (name + L".lnk"), startup / (name + L".lnk")};
    }
    static UserLinks current(const wchar_t *name, const wchar_t *exe) {
        return of(known(FOLDERID_LocalAppData), known(FOLDERID_Programs), known(FOLDERID_Startup), name, exe);
    }
    enum class Status { Missing, Owned, Unexpected };
    Status status() const {
        if (!local(login) || !local(program)) return Status::Unexpected;
        if (GetFileAttributesW(login.c_str()) == INVALID_FILE_ATTRIBUTES &&
            (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND))
            return Status::Missing;
        return Link{}.matches(login, program, L"--quiet") ? Status::Owned : Status::Unexpected;
    }
    bool setLogin(bool requested) const {
        const Status current = status();
        if (current == Status::Unexpected || !plain(program, false)) return false;
        if (requested == (current == Status::Owned)) return true;
        if (!requested) return DeleteFileW(login.c_str()) != 0;
        if (!plain(login.parent_path(), true)) {
            if (!plain(login.parent_path().parent_path(), true) ||
                !CreateDirectoryW(login.parent_path().c_str(), nullptr)) return false;
        }
        GUID guid{};
        wchar_t suffix[42]{};
        if (FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, suffix, 42)) return false;
        const auto tmp = login.parent_path() / (std::wstring(suffix) + L".tmp");
        const bool ok = Link{}.write(tmp, program, L"--quiet", L"Open Shadow in the notification area") &&
                        Link{}.matches(tmp, program, L"--quiet") &&
                        MoveFileExW(tmp.c_str(), login.c_str(), MOVEFILE_WRITE_THROUGH);
        if (!ok && plain(tmp, false)) DeleteFileW(tmp.c_str());
        return ok;
    }
};
} // namespace shadowSetup
