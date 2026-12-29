// Link in place of PetHome.cpp. Offscreen tests only use their own copy of
// the pack, never the network, an installed pet or a user's library.
#include "PetSupply.hpp"

namespace win {
bool preloadTestLibrary = true;
const updates::Path &testLibraryFolder() {
    static const auto folder = updates::Path(folderOf(thisFile())) / L"Tests.local" /
                               (preloadTestLibrary ? L"All" : updates::freshId());
    return folder;
}
PetSupply &PetSupply::shared() {
    static PetSupply library(testLibraryFolder());
    static const bool loaded = [] {
        if (!preloadTestLibrary || library.entries().empty())
            return false;
        const auto pack = library.adjacent();
        library.validate(pack);
        updates::Work work;
        for (const auto &e : library.entries())
            if (!library.ready(e.name))
                library.install(e.name, library.slice(e.name, pack), work);
        return true;
    }();
    (void)loaded;
    return library;
}
} // namespace win
