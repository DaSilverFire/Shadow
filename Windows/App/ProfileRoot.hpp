#pragma once
// The local room preview has a separate executable, registry root and data
// directory. The production app never changes roots based on input or a file.
#ifdef SHADOW_ROOM_PREVIEW
#define SHADOW_SETTINGS L"Software\\ShadowCat\\PlayroomPreview134"
#define SHADOW_DATA_FOLDER L"Shadow Playroom Preview 0.7.0 (134)"
#define SHADOW_WINDOW_CLASS L"ShadowPlayroomWindow134"
#define SHADOW_PANEL_CLASS L"ShadowPlayroomPanel134"
// Playroom 138 keeps 134's data, registry and singleton identities.
#define SHADOW_WINDOW_TITLE L"Shadow Playroom Preview 0.7.0 (138)"
#else
#define SHADOW_SETTINGS L"Software\\ShadowCat\\Companion"
#define SHADOW_DATA_FOLDER L"Shadow"
#define SHADOW_WINDOW_CLASS L"ShadowWindow"
#define SHADOW_PANEL_CLASS L"ShadowPanel"
#define SHADOW_WINDOW_TITLE L"Shadow"
#endif
