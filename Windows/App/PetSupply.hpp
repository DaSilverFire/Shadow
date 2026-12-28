#pragma once
#include "Species.hpp"
#include "UpdatePackage.hpp"
#include <set>
#include <future>

namespace win {
// The executable's immutable index is the only source of names, byte ranges and checksums.
struct PetEntry {
    wstring name, key;
    SCSpecies family = SCSpeciesCat;
    bool included = false;
    uint64_t offset = 0, length = 0;
    std::string hash;
    Resource face, model, motion;
};

class PetSupply {
    using Path = updates::Path;
    Path directory;
    vector<PetEntry> catalog;
    mutable std::mutex mutex;
    mutable std::set<wstring> inspected, installed;
    uint64_t total = 0;
    Path destination(const PetEntry &) const;
    std::string local(const PetEntry &) const;
    static void check(const PetEntry &, const std::string &);
    void loadIndex(Resource);

  public:
    using Progress = std::function<void(double)>;
    static PetSupply &shared();
    explicit PetSupply(Path root = {});
    const auto &entries() const { return catalog; }
    uint64_t size() const { return total; }
    const PetEntry *find(const wstring &) const;
    bool ready(const wstring &) const;
    static wstring filename();
    Path adjacent() const;
    void validate(const Path &) const;
    std::string slice(const wstring &, const Path &) const;
    void install(const wstring &, const std::string &, const updates::Work &);
    void acquire(const wstring &, const Path &, const updates::Work &, const Progress &);
    void remove(const wstring &);
    SCModel *load(const wstring &, int links = -1, bool motionOnly = false);
};

// Owned by the window controller, shared with replacement pages after a
// graphics reset. The worker only touches immutable inputs and atomics.
class PetDownloads {
    std::shared_ptr<updates::Work> work;
    std::future<void> job;
    vector<wstring> names;
    wstring selection;

  public:
    updates::Path pack;
    wstring issue;
    ~PetDownloads() { cancel(); }
    bool busy() const { return job.valid(); }
    void choosePack(const updates::Path &);
    void start(vector<wstring> requested, bool select);
    void cancel();
    void stay() { selection.clear(); }
    wstring poll();
    double fraction() const;
    wstring current() const;
};
} // namespace win
