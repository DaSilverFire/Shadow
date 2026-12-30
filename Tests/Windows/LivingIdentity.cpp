// Runs without starting either version. Pin the isolated launcher to the 0.6.1 collection.
#include "ProfileRoot.hpp"
#include "../Version.h"
#include <cstdio>
#include <string_view>
using namespace std::literals;
int main() {
    if (SHADOW_SETTINGS != L"Software\\ShadowCat\\DragPreview116"sv ||
        SHADOW_DATA_FOLDER != L"Shadow Drag Preview 0.6.0 (116)"sv ||
        SHADOW_WINDOW_CLASS != L"ShadowDragWindow116"sv ||
        SHADOW_PANEL_CLASS != L"ShadowDragPanel116"sv) {
        std::puts("FAIL preview reuses an earlier profile or window class");
        return 1;
    }
    if (SHADOW_PET_VERSION != "0.6.1"sv || SHADOW_LABEL != "0.6.0 (116)"sv) {
        std::puts("FAIL preview needs build 116 with the pinned 0.6.1 collection");
        return 1;
    }
    std::puts("PASS distinct preview profile, window and panel, 0.6.0 build 116, catalog 0.6.1");
}
