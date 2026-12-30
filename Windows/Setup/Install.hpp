#pragma once
// Native Windows Installer handles registration, transaction rollback,
// upgrade and removal. This bootstrapper never requests administrative rights.
#include "UserLinks.hpp"
#include <bcrypt.h>
#include <msi.h>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
#include "PackageInfo.hpp"

namespace shadowSetup {
struct Problem { const wchar_t *text; };
inline void require(bool ok, const wchar_t *text) { if (!ok) throw Problem{text}; }
constexpr auto damaged = L"Setup could not verify its Windows package. Get another copy and try again.";
constexpr auto permission = L"Choose a writable local Windows profile and check your free space.";
using std::wstring;
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE value = nullptr) : h(value) {}
    Handle(const Handle &) = delete;
    bool ok() const { return h && h != INVALID_HANDLE_VALUE; }
    ~Handle() { if (ok()) CloseHandle(h); }
};

struct Digest {
    BCRYPT_ALG_HANDLE provider = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    Digest() {
        require(BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0, damaged);
        if (BCryptCreateHash(provider, &hash, nullptr, 0, nullptr, 0, 0) < 0) {
            BCryptCloseAlgorithmProvider(provider, 0);
            throw Problem{damaged};
        }
    }
    ~Digest() { BCryptDestroyHash(hash); BCryptCloseAlgorithmProvider(provider, 0); }
    Digest(const Digest &) = delete;
    void add(const void *bytes, size_t n) {
        require(n <= 0x7fffffff &&
                BCryptHashData(hash, (BYTE *)bytes, ULONG(n), 0) >= 0, damaged);
    }
    bool matches(const char *hex) {
        BYTE result[32]{};
        require(BCryptFinishHash(hash, result, sizeof result, 0) >= 0, damaged);
        constexpr char digits[] = "0123456789abcdef";
        for (BYTE b : result) {
            if (*hex++ != digits[b >> 4] || *hex++ != digits[b & 15]) return false;
        }
        return !*hex;
    }
};
inline bool checkFile(const Path &path, size_t size, const char *sum) {
    if (!plain(path, false)) return false;
    Handle input(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    LARGE_INTEGER len{};
    if (!input.ok() || !GetFileSizeEx(input.h, &len) || len.QuadPart != LONGLONG(size)) return false;
    Digest digest;
    std::array<BYTE, 65536> bytes{};
    while (size) {
        const auto next = DWORD(std::min(size, bytes.size()));
        DWORD done = 0;
        if (!ReadFile(input.h, bytes.data(), next, &done, nullptr) || done != next) return false;
        digest.add(bytes.data(), done);
        size -= done;
    }
    return digest.matches(sum);
}
struct Embedded {
    const BYTE *data = nullptr;
    DWORD length = 0;
    explicit Embedded(HMODULE module) {
        const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(201), RT_RCDATA);
        require(resource && (length = SizeofResource(module, resource)) == packageBytes, damaged);
        HGLOBAL bytes = LoadResource(module, resource);
        require(bytes && (data = static_cast<const BYTE *>(LockResource(bytes))) != nullptr, damaged);
        Digest hash;
        hash.add(data, length);
        require(hash.matches(packageSHA), damaged);
    }
};
struct Temporary {
    Path folder;
    Path file;
    Temporary() {
        wchar_t temp[32768]{}, name[48]{};
        GUID guid{};
        const auto n = GetTempPathW(32768, temp);
        require(n && n < 32768 && SUCCEEDED(CoCreateGuid(&guid)) && StringFromGUID2(guid, name, 48), permission);
        folder = Path(temp) / (wstring(L"Shadow-") + name);
        file = folder / L"Shadow.msi";
        require(local(folder) && CreateDirectoryW(folder.c_str(), nullptr), permission);
    }
    ~Temporary() {
        if (plain(folder, true)) {
            if (plain(file, false)) DeleteFileW(file.c_str());
            RemoveDirectoryW(folder.c_str());
        }
    }
    void extract(const Embedded &msi) const {
        Handle output(CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        require(output.ok(), permission);
        for (DWORD at = 0; at < msi.length;) {
            const DWORD n = std::min(DWORD(1024 * 1024), msi.length - at);
            DWORD written = 0;
            require(WriteFile(output.h, msi.data + at, n, &written, nullptr) && written == n, permission);
            at += n;
        }
        require(FlushFileBuffers(output.h), permission);
    }
};
inline bool present(const Path &p) {
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    require(GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND, permission);
    return false;
}
inline bool currentOrOlder(const Path &exe) {
    const DWORD n = GetFileVersionInfoSizeW(exe.c_str(), nullptr);
    if (!n || n > 1024 * 1024) return false;
    std::vector<BYTE> data(n);
    VS_FIXEDFILEINFO *info = nullptr;
    UINT count = 0;
    return GetFileVersionInfoW(exe.c_str(), 0, n, data.data()) &&
           VerQueryValueW(data.data(), L"\\", reinterpret_cast<void **>(&info), &count) &&
           info && count >= sizeof *info && info->dwSignature == VS_FFI_SIGNATURE &&
           (info->dwFileVersionMS < versionHigh ||
            (info->dwFileVersionMS == versionHigh && info->dwFileVersionLS <= versionLow));
}
struct Installation {
    UserLinks links = UserLinks::current(title, executable);
    bool registered = false, sameBuild = false, login = false;
    void preflight() {
        require(local(links.program) && local(links.start) && local(links.login), permission);
        registered = sameBuild = false;
        wchar_t related[39]{};
        for (DWORD i = 0;; ++i) {
            const UINT code = MsiEnumRelatedProductsW(upgradeCode, 0, i, related);
            if (code == ERROR_NO_MORE_ITEMS) break;
            require(code == ERROR_SUCCESS && i < 128, L"Windows Installer couldn’t check earlier copies.");
            if (MsiQueryProductStateW(related) != INSTALLSTATE_DEFAULT) continue;
            registered = true;
            if (!_wcsicmp(related, productCode)) sameBuild = true;
        }
        const auto root = links.program.parent_path();
        if (present(root)) {
            require(plain(root, true), permission);
            for (const auto &entry : files) {
                const auto p = root / entry.name;
                require(local(p), permission);
                if (present(p))
                    require(registered && plain(p, false),
                            L"An unmanaged copy or other files use the install location. Setup left them unchanged.");
            }
        }
        if (present(links.program)) {
            require(currentOrOlder(links.program),
                    L"An existing copy is newer or its version cannot be verified. Setup left it unchanged.");
            Handle guard(CreateFileW(links.program.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ, nullptr,
                                     OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
            require(guard.ok(), L"Quit this copy of Shadow from the tray and try again. Your files are unchanged.");
        }
        if (present(links.start))
            require(registered && Link{}.matches(links.start, links.program, L""),
                    L"A different Start menu shortcut uses this name. Setup left it unchanged.");
        const auto status = links.status();
        require(status != UserLinks::Status::Unexpected, L"Another sign-in shortcut uses this name. Setup left it unchanged.");
        login = status == UserLinks::Status::Owned;
    }
    bool exact() const {
        for (const auto &entry : files) {
            const auto p = links.program.parent_path() / entry.name;
            if (!local(p) || !checkFile(p, entry.bytes, entry.sha)) return false;
        }
        return Link{}.matches(links.start, links.program, L"");
    }
    enum class Result { Cancelled, Installed, LoginIssue };
    Result install(const Embedded &source, bool signIn, bool progress) {
        Temporary stage;
        stage.extract(source);
        require(checkFile(stage.file, packageBytes, packageSHA), damaged);
        preflight();
        const auto quiet = INSTALLUILEVEL_NONE;
        const auto basic = INSTALLUILEVEL(INSTALLUILEVEL_BASIC | INSTALLUILEVEL_PROGRESSONLY);
        const auto initial = MsiSetInternalUI(progress ? basic : quiet, nullptr);
        const UINT result = MsiInstallProductW(stage.file.c_str(),
            sameBuild ? L"REBOOT=ReallySuppress REINSTALL=ALL REINSTALLMODE=vamus" : L"REBOOT=ReallySuppress");
        MsiSetInternalUI(initial, nullptr);
        if (result == ERROR_INSTALL_USEREXIT) return Result::Cancelled;
        if (result == ERROR_INSTALL_ALREADY_RUNNING)
            throw Problem{L"Another installation is running. Finish it before opening Setup again."};
        require(result == ERROR_SUCCESS, L"Windows Installer couldn’t complete Setup. Quit Shadow, check your free space and try again.");
        require(exact(), L"Setup couldn’t verify all installed files and the Start shortcut. Try running Setup again.");
        return links.setLogin(signIn) ? Result::Installed : Result::LoginIssue;
    }
};
} // namespace shadowSetup
