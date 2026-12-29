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
    mutable std::set<wstring> inspected, installed, previous;
    uint64_t total = 0;
    Path destination(const PetEntry &) const;
    std::string local(const PetEntry &, bool *prior = nullptr) const;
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
    bool updateAvailable(const wstring &) const;
    bool offered(const wstring &) const;
    static wstring filename();
    Path adjacent() const;
    void validate(const Path &) const;
    std::string slice(const wstring &, const Path &) const;
    void install(const wstring &, const std::string &, const updates::Work &);
    void acquire(const wstring &, const Path &, const updates::Work &, const Progress &);
    void remove(const wstring &);
    SCModel *load(const wstring &, int links = -1, bool motionOnly = false, bool *prior = nullptr);
};

// Owned by the window controller, shared with replacement pages after a
// graphics reset. The worker only touches immutable inputs and atomics.
class PetDownloads {
    struct Transfer;
    std::shared_ptr<Transfer> work;
    std::future<void> job;
    vector<wstring> names;
    wstring selection;
    // Checked pets outlive the current search, tray panel and graphics device.
    // Only the UI thread edits this set. Each worker owns a separate snapshot.
    std::set<wstring> picks;
    std::set<wstring> replacements;
    bool editing = false, batch = false, cancelling = false, refreshing = false;
    void finishBatch();

  public:
    updates::Path pack;
    wstring issue, notice;
    ~PetDownloads() { cancel(); }
    bool busy() const { return job.valid(); }
    bool stopping() const { return busy() && cancelling; }
    size_t count() const { return busy() ? names.size() : 0; }
    size_t completed() const;
    bool selecting() const { return editing; }
    bool updating(const wstring &name) const { return busy() && replacements.contains(name); }
    const auto &selected() const { return picks; }
    void selectMode(bool);
    void mark(const vector<wstring> &, bool on);
    void getSelected();
    void choosePack(const updates::Path &);
    void start(vector<wstring> requested, bool select, bool refresh = false);
    void cancel();
    void stay() { selection.clear(); }
    wstring poll();
    double fraction() const;
    wstring current() const;
};
} // namespace win
