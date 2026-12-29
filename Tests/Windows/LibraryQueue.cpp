// Drive the production batch worker with local bytes, including overlapping
// ranges, an interrupted sibling, a bad digest and cancellation before commit.
#include "PetSupply.hpp"
#include <cstdio>

namespace win {
extern bool preloadTestLibrary;
}
using namespace win;
using namespace win::updates;

namespace {
enum class Mode { Corrupt, Good, Wait };
Mode mode = Mode::Corrupt;
Path pack;
std::atomic<int> live{0}, peak{0}, calls{0};
std::atomic<bool> paired{false};
std::mutex mutex;
std::map<wstring, int> requests;
int checks = 0;
void test(bool ok, const char *message) {
    require(ok, message);
    ++checks;
}
struct InFlight {
    InFlight() {
        ++calls;
        const int n = ++live;
        if (n == 2)
            paired = true;
        int prior = peak;
        while (n > prior && !peak.compare_exchange_weak(prior, n)) {
        }
    }
    ~InFlight() { --live; }
};
template <class Done> void waitFor(Done done, const Work &work) {
    const auto end = now() + 20;
    while (!done()) {
        work.check();
        require(now() < end, "simulated request timed out");
        Sleep(2);
    }
}
void finish(PetDownloads &task) {
    const auto end = now() + 45;
    double previous = 0;
    while (task.busy() && now() < end) {
        const double fraction = task.fraction();
        require(fraction >= previous && fraction <= 1 && !task.current().empty(),
                "nonmonotone progress");
        previous = fraction;
        require(task.poll().empty(), "a batch requested activation");
        Sleep(2);
    }
    test(!task.busy() && !live, "worker joined before retry");
}
} // namespace

namespace win::updates {
void get(const string &, uint64_t, const Work &, const Sink &) {
    throw std::runtime_error("unexpected transport");
}
bool unmetered() {
    return false;
}
void getPet(const PetRange &r, const Work &work, const Sink &write) {
    InFlight active;
    const auto &lib = PetSupply::shared();
    const auto &entries = lib.entries();
    const auto it = std::find_if(entries.begin(), entries.end(), [&](const auto &e) {
        return !e.included && e.offset == r.offset && e.length == r.count;
    });
    require(it != entries.end() && r.total == lib.size(), "range outside pinned catalog");
    {
        std::lock_guard hold(mutex);
        ++requests[it->name];
    }
    auto bytes = lib.slice(it->name, pack);
    if (mode == Mode::Wait) {
        write(reinterpret_cast<const uint8_t *>(bytes.data()), 128);
        waitFor([] { return false; }, work);
    }
    if (mode == Mode::Corrupt) {
        waitFor([] { return paired.load(); }, work);
        if (it->name == L"Jun") {
            waitFor([&] { return lib.ready(L"Honey"); }, work);
            bytes[bytes.size() / 2] ^= 1;
        } else if (it->name != L"Honey") {
            waitFor([] { return false; }, work);
        }
    }
    const auto *p = reinterpret_cast<const uint8_t *>(bytes.data());
    for (size_t i = 0; i < bytes.size(); i += 49152) {
        work.check();
        write(p + i, std::min<size_t>(49152, bytes.size() - i));
    }
}
} // namespace win::updates

int wmain() {
    try {
        preloadTestLibrary = false;
        auto &lib = PetSupply::shared();
        pack = Path(thisFile()).parent_path().parent_path() / lib.filename();
        lib.validate(pack);
        test(lib.adjacent().empty(), "test must be in a private subdirectory");
        PetDownloads task;
        task.selectMode(true);
        task.mark({L"Shadow", L"HeroDoesNotExist", L"Jun", L"Jun", L"Honey", L"Stripe", L"Timber"},
                  true);
        test(task.selected().size() == 4, "skip unknown, built-in and duplicate IDs");
        task.getSelected();
        task.start({L"Hazel"}, true);
        task.mark({L"Hazel"}, true);
        test(task.count() == 4 && task.busy(), "immutable batch while active");
        finish(task);
        test(peak == 2 && paired, "maximum two simultaneous requests");
        test(lib.ready(L"Honey") && !lib.ready(L"Jun") && !lib.ready(L"Hazel"),
             "verified result survives bad sibling");
        test(task.selecting() && !task.issue.empty() &&
                 task.selected() == std::set<wstring>{L"Jun", L"Stripe", L"Timber"},
             "retry only unfinished names");
        const auto afterFailure = calls.load();
        mode = Mode::Good;
        task.getSelected();
        finish(task);
        test(task.issue.empty() && !task.selecting() && requests[L"Honey"] == 1 &&
                 calls == afterFailure + 3,
             "successful retry never fetches completed bodies");
        for (const auto *pet : {L"Jun", L"Stripe", L"Timber"})
            test(lib.ready(pet), "install after retry");
        mode = Mode::Wait;
        task.start({L"Jun", L"Berry", L"Berry", L"Petal", L"Boba", L"Toast"}, false);
        waitFor([&] { return live == 2 && task.fraction() > 0; }, Work{});
        test(task.count() == 4, "filtered batch also skips installed and duplicate pets");
        task.cancel();
        finish(task);
        test(task.selecting() && task.issue.empty() &&
                 task.selected() == std::set<wstring>{L"Berry", L"Petal", L"Boba", L"Toast"},
             "interrupted network requests remain selected");
        const auto beforeOffline = calls.load();
        task.choosePack(pack);
        task.getSelected();
        finish(task);
        test(!task.selecting() && !task.busy() && task.issue.empty() && calls == beforeOffline &&
                 lib.ready(L"Berry") && lib.ready(L"Petal") && lib.ready(L"Boba") && lib.ready(L"Toast"),
             "retry from offline pack");
        std::printf("PASS %d checks, peak %d requests, one corrupt range, cancellation and offline "
                    "retry. No network.\n",
                    checks, peak.load());
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checks, e.what());
        return 1;
    }
}
