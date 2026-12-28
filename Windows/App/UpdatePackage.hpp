#pragma once
#include "Updates.hpp"
#include <filesystem>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace win::updates {
using std::string;
using std::string_view;
namespace fs = std::filesystem;
using Path = fs::path;
using Key = std::array<uint8_t, 32>;
constexpr uint64_t maxZip = 512ull << 20;
constexpr size_t maxFeed = 64 << 10, maxCatalog = 2'000'000;
constexpr char feedName[] = "Shadow-Windows.json";
constexpr char releaseSite[] = "https://github.com/DaSilverFire/Shadow/releases";
constexpr char releaseIndex[] = "https://api.github.com/repos/DaSilverFire/Shadow/releases?per_page=20";
constexpr char domain[] = "Shadow Desktop Windows x64 update 1\n";
constexpr char invalid[] = "Shadow could not verify this update. Your copy is unchanged.";
constexpr char problem[] = "Shadow needs a writable folder with room for the update and a backup.";
constexpr char offline[] = "Couldn’t reach GitHub. Check your connection and try again.";
constexpr char cancelled[] = "Cancelled. Your copy is unchanged.";
inline void require(bool ok, const char *message = invalid) {
    if (!ok)
        throw std::runtime_error(message);
}
struct Handle {
    HANDLE h = nullptr;
    Handle() = default;
    explicit Handle(HANDLE v) : h(v) {}
    ~Handle() { close(); }
    Handle(const Handle &) = delete;
    Handle(Handle &&o) noexcept : h(std::exchange(o.h, nullptr)) {}
    Handle &operator=(Handle &&o) noexcept { close(); h = std::exchange(o.h, nullptr); return *this; }
    explicit operator bool() const { return h && h != INVALID_HANDLE_VALUE; }
    void close() {
        if (*this)
            CloseHandle(h);
        h = nullptr;
    }
};
struct Work {
    std::atomic<bool> cancel = false;
    std::atomic<int> progress = 0;
    void check() const { require(!cancel, cancelled); }
};
using Sink = std::function<void(const uint8_t *, size_t)>;
using Transport = std::function<void(const string &, uint64_t, const Work &, const Sink &)>;
struct Release {
    string label, tag;
    bool signedFeed = false;
    string url(const string &name) const;
};
struct File {
    string name, hash;
    uint64_t offset{}, size{};
};
struct Package {
    Release release;
    string file, hash, notes, envelope;
    uint64_t size = 0;
    int revision = 0;
    vector<File> files;
    Path local;
};
using Numbers = std::array<unsigned, 4>;
std::optional<Numbers> numbers(string_view);
std::optional<std::pair<unsigned, Numbers>> releaseOrder(string_view);
std::optional<Release> latest(string_view);
Key publicKey();
const vector<string> &paths();
void validDownload(const string &url, bool redirect);
Package authenticate(string_view, const Key &, const std::optional<Release> & = {});
Package localPackage(const Path &, const Key &);
struct Result {
    Phase phase = Phase::Failed;
    string latest, message;
    std::shared_ptr<Package> package;
};
Result check(const Work &, const Transport &, const Key &);
void get(const string &, uint64_t, const Work &, const Sink &);
bool unmetered();
string bytesDigest(string_view);
struct PetRange {
    uint64_t offset, count, total;
    bool valid() const;
    wstring bytes() const;
    bool accepts(DWORD status, const wstring &range, std::optional<uint64_t> length) const;
};
void getPet(const PetRange &, const Work &, const Sink &);
string digest(const Path &, uint64_t expected = 0, const Work *work = nullptr);
string readText(const Path &, size_t limit);
void writeText(const Path &, string_view);
bool isPlain(const Path &, bool directory);
void safeRoot(const Path &);
bool validId(const wstring &);
wstring freshId();
struct Staged {
    Path root, stage;
    Package package;
    wstring id;
    Staged(const Path &, const Package &);
    ~Staged();
    Staged(const Staged &) = delete;
    bool keep = false;
};
std::shared_ptr<Staged> download(const Package &, const Path &, Work &, const Transport &);
void verify(const Path &folder, const Package &, const Work *work = nullptr);
void clean(const Path &stage);
void checkIdentity(const Path &, const string &version, int build);
struct Handoff {
    Handle process, go, abandon;
    Path backup;
    bool sent = false;
    ~Handoff();
    bool start();
};
std::shared_ptr<Handoff> prepare(Staged &, const Work &);
int applyWithKey(int argc, wchar_t **argv, const Key &);
} // namespace win::updates
