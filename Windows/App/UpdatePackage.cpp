// The release is a normal ZIP in stored mode. Its signed file table gives
// offsets and hashes for the known release files, so no archive paths or
// instructions are ever interpreted. Download and hash in bounded chunks.
#include "UpdatePackage.hpp"
#include <bcrypt.h>

namespace win::updates {
namespace {
class Hash {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE value = nullptr;
  public:
    Hash() {
        require(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0);
        if (BCryptCreateHash(algorithm, &value, nullptr, 0, nullptr, 0, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
            throw std::runtime_error(invalid);
        }
    }
    ~Hash() { BCryptDestroyHash(value); BCryptCloseAlgorithmProvider(algorithm, 0); }
    Hash(const Hash &) = delete;
    void add(const uint8_t *bytes, size_t n) {
        require(n <= maxZip && BCryptHashData(value, const_cast<PUCHAR>(bytes), ULONG(n), 0) >= 0);
    }
    string end() {
        uint8_t result[32]{};
        require(BCryptFinishHash(value, result, sizeof result, 0) >= 0);
        string s;
        constexpr char hex[] = "0123456789abcdef";
        for (auto v : result) {
            s += hex[v >> 4];
            s += hex[v & 15];
        }
        return s;
    }
};
Handle openRead(const Path &path) {
    Handle h(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    require(h && GetFileType(h.h) == FILE_TYPE_DISK && GetFileInformationByHandle(h.h, &info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)));
    return h;
}
void stream(const Path &path, uint64_t limit, uint64_t expected, const Work *work, const Sink &write) {
    auto h = openRead(path);
    LARGE_INTEGER n{};
    require(GetFileSizeEx(h.h, &n) && n.QuadPart > 0 && uint64_t(n.QuadPart) <= limit &&
            (!expected || expected == uint64_t(n.QuadPart)));
    std::array<uint8_t, 64 * 1024> block;
    uint64_t remain = n.QuadPart;
    while (remain) {
        if (work)
            work->check();
        DWORD got = 0;
        require(ReadFile(h.h, block.data(), DWORD(std::min<uint64_t>(remain, block.size())), &got, nullptr) && got);
        write(block.data(), got);
        remain -= got;
    }
}
Handle create(const Path &path) {
    Handle h(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    require(bool(h), problem);
    return h;
}
void put(HANDLE h, const void *p, size_t n) {
    DWORD done = 0;
    require(n <= maxZip && WriteFile(h, p, DWORD(n), &done, nullptr) && done == n, problem);
}
void finish(Handle &h) {
    require(FlushFileBuffers(h.h) != FALSE, problem);
    h.close();
}
bool allowedFolder(const Path &path) {
    const auto attrs = GetFileAttributesW(path.c_str());
    return attrs == INVALID_FILE_ATTRIBUTES ? GetLastError() == ERROR_FILE_NOT_FOUND : isPlain(path, true);
}
} // namespace

bool isPlain(const Path &p, bool directory) {
    const DWORD attr = GetFileAttributesW(p.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_REPARSE_POINT) &&
           bool(attr & FILE_ATTRIBUTE_DIRECTORY) == directory;
}
void safeRoot(const Path &root) {
    require(root.is_absolute() && root != root.root_path() && root.root_name().native().size() == 2 &&
            isPlain(root, true) && allowedFolder(root / "Creator") && allowedFolder(root / "Licenses"), problem);
    const auto drive = GetDriveTypeW(root.root_path().c_str());
    require(drive == DRIVE_FIXED || drive == DRIVE_REMOVABLE, "Open Shadow from a writable local folder to install an update.");
}
string readText(const Path &p, size_t limit) {
    string text;
    stream(p, limit, 0, nullptr, [&](const uint8_t *data, size_t size) { text.append(reinterpret_cast<const char *>(data), size); });
    return text;
}
void writeText(const Path &file, string_view text) {
    auto h = create(file);
    put(h.h, text.data(), text.size());
    finish(h);
}
string bytesDigest(string_view data) {
    Hash hash;
    hash.add(reinterpret_cast<const uint8_t *>(data.data()), data.size());
    return hash.end();
}
string digest(const Path &path, uint64_t expected, const Work *work) {
    Hash hash;
    stream(path, maxZip, expected, work, [&](const uint8_t *p, size_t size) { hash.add(p, size); });
    return hash.end();
}
bool validId(const wstring &id) {
    return id.size() == 32 && id.find_first_not_of(L"0123456789abcdef") == wstring::npos;
}
wstring freshId() {
    GUID id{};
    require(SUCCEEDED(CoCreateGuid(&id)), problem);
    wchar_t tag[39]{};
    require(StringFromGUID2(id, tag, 39) == 39, problem);
    wstring result;
    for (wchar_t c : tag)
        if (c && c != L'-' && c != L'{' && c != L'}')
            result.push_back(WCHAR(std::towlower(c)));
    require(validId(result));
    return result;
}
Staged::Staged(const Path &where, const Package &pkg) : root(where), package(pkg), id(freshId()) {
    safeRoot(root);
    stage = root / (L".shadow-update-" + id);
    ULARGE_INTEGER room{};
    require(GetDiskFreeSpaceExW(root.c_str(), &room, nullptr, nullptr) && room.QuadPart >= pkg.size * 2 + (32ull << 20),
            "Free some disk space for Shadow and its backup, then try again.");
    require(CreateDirectoryW(stage.c_str(), nullptr) != FALSE, problem);
}
Staged::~Staged() {
    if (!keep) {
        try { clean(stage); } catch (...) {}
    }
}
void clean(const Path &stage) {
    const auto name = stage.filename().wstring();
    if (!name.starts_with(L".shadow-update-") || !validId(name.substr(15)) || !isPlain(stage, true))
        return;
    // Never recursively delete an unknown tree or follow a directory junction.
    for (const auto &s : paths()) {
        const auto p = stage / s;
        if (isPlain(p.parent_path(), true) && isPlain(p, false))
            DeleteFileW(p.c_str());
    }
    if (isPlain(stage / feedName, false))
        DeleteFileW((stage / feedName).c_str());
    for (auto name_ : {"Creator", "Licenses"})
        if (isPlain(stage / name_, true))
            RemoveDirectoryW((stage / name_).c_str());
    RemoveDirectoryW(stage.c_str());
}
void checkIdentity(const Path &exe, const string &label, int revision) {
    auto h = openRead(exe);
    DWORD got = 0, ignored = 0;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    require(ReadFile(h.h, &dos, sizeof dos, &got, nullptr) && got == sizeof dos && dos.e_magic == IMAGE_DOS_SIGNATURE &&
            dos.e_lfanew > 0 && dos.e_lfanew < (1 << 20) && SetFilePointer(h.h, dos.e_lfanew, nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
            ReadFile(h.h, &nt, sizeof nt, &got, nullptr) && got == sizeof nt && nt.Signature == IMAGE_NT_SIGNATURE &&
            nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 && nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
            !(nt.FileHeader.Characteristics & IMAGE_FILE_DLL));
    const DWORD size = GetFileVersionInfoSizeW(exe.c_str(), &ignored);
    require(size && size < (1u << 20));
    vector<uint8_t> info(size);
    void *data = nullptr;
    UINT count = 0;
    require(GetFileVersionInfoW(exe.c_str(), 0, size, info.data()) &&
            VerQueryValueW(info.data(), L"\\", &data, &count) && count >= sizeof(VS_FIXEDFILEINFO));
    const auto &v = *static_cast<VS_FIXEDFILEINFO *>(data);
    const auto literal = numbers(label);
    require(literal && (*literal)[0] == HIWORD(v.dwFileVersionMS) &&
            (*literal)[1] == LOWORD(v.dwFileVersionMS) && (*literal)[2] == HIWORD(v.dwFileVersionLS));
    // The fourth fixed field is the build counter. Match the literal
    // ProductVersion string too, including the complete display suffix.
    if (std::count(label.begin(), label.end(), '.') == 3 || (*literal)[0] == 0) {
        const wstring expected(label.begin(), label.end());
        require(
            VerQueryValueW(info.data(), L"\\StringFileInfo\\040904b0\\ProductVersion", &data, &count) &&
            count == expected.size() + 1 &&
            !std::wcscmp(static_cast<const wchar_t *>(data), expected.c_str()));
    }
    require(v.dwSignature == VS_FFI_SIGNATURE && v.dwFileType == VFT_APP &&
            v.dwProductVersionMS == v.dwFileVersionMS && v.dwProductVersionLS == v.dwFileVersionLS &&
            LOWORD(v.dwFileVersionLS) == revision);
    require(VerQueryValueW(info.data(), L"\\StringFileInfo\\040904b0\\OriginalFilename", &data, &count) &&
            count == 11 && !std::wcscmp(static_cast<const wchar_t *>(data), L"Shadow.exe"));
}
void verify(const Path &folder, const Package &pkg, const Work *work) {
    safeRoot(folder);
    for (const auto &file : pkg.files)
        require(digest(folder / file.name, file.size, work) == file.hash);
    checkIdentity(folder / "Shadow.exe", pkg.release.label, pkg.revision);
}
std::shared_ptr<Staged> download(const Package &p, const Path &root, Work &work, const Transport &read) {
    work.check();
    const auto copy = std::make_shared<Staged>(root, p);
    const Path &dir = copy->stage;
    for (const auto &f : {"Creator", "Licenses"})
        require(CreateDirectoryW((dir / f).c_str(), nullptr) != FALSE, problem);
    Hash entire;
    uint64_t total = 0;
    size_t next = 0;
    Handle file;
    // Only accept the signed byte ranges, in order. Headers, comments and
    // the ZIP directory never supply names or an extraction destination.
    const Sink consume = [&](const uint8_t *data, size_t n) {
        work.check();
        require(n <= p.size - total);
        entire.add(data, n);
        const uint64_t end = total + n;
        while (next < p.files.size()) {
            const auto &part = p.files[next];
            if (part.offset >= end)
                break;
            if (!file)
                file = create(dir / part.name);
            const auto from = std::max(total, part.offset);
            const auto until = std::min(end, part.offset + part.size);
            require(until > from);
            put(file.h, data + (from - total), size_t(until - from));
            if (until < part.offset + part.size)
                break;
            finish(file);
            ++next;
        }
        total = end;
        work.progress = int(total * 96 / p.size);
    };
    if (p.local.empty())
        read(p.release.url(p.file), p.size, work, consume);
    else
        stream(p.local, p.size, p.size, &work, consume);
    require(total == p.size && next == p.files.size() && !file && entire.end() == p.hash);
    verify(dir, p, &work);
    work.check();
    writeText(dir / feedName, p.envelope);
    work.progress = 100;
    return copy;
}
} // namespace win::updates
