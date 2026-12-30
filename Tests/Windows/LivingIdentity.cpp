// Runs without starting either version. Pin the isolated launcher to the 0.7.0 collection.
#include "ProfileRoot.hpp"
#include "../Version.h"
#include <cstdio>
#include <string_view>
using namespace std::literals;
int main() {
    if (SHADOW_SETTINGS != L"Software\\ShadowCat\\PlayroomPreview134"sv ||
        SHADOW_DATA_FOLDER != L"Shadow Playroom Preview 0.7.0 (134)"sv ||
        SHADOW_WINDOW_CLASS != L"ShadowPlayroomWindow134"sv ||
        SHADOW_PANEL_CLASS != L"ShadowPlayroomPanel134"sv) {
        std::puts("FAIL preview reuses an earlier profile or window class");
        return 1;
    }
    if (SHADOW_PET_VERSION != "0.7.0"sv || SHADOW_LABEL != "0.7.0 (138)"sv ||
        SHADOW_WINDOW_TITLE != L"Shadow Playroom Preview 0.7.0 (138)"sv) {
        std::puts("FAIL preview needs build 138 with the pinned 0.7.0 collection");
        return 1;
    }
    std::puts("PASS shared Playroom profile, window and panel, 0.7.0 build 138, catalog 0.7.0");
}
