#include "SoundLibrary.hpp"
#include "ProfileRoot.hpp"
#include <filesystem>
#include <shlobj.h>

namespace win::sounds {
Library &Library::here() {
    static Library instance([]() -> wstring {
        PWSTR p = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) return {};
        const std::filesystem::path base(p);
        CoTaskMemFree(p);
        return (base / SHADOW_DATA_FOLDER / L"Sound Library").wstring();
    }());
    return instance;
}
} // namespace win::sounds
