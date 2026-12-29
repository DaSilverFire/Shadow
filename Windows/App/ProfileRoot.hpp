#pragma once
// The local room preview has a separate executable, registry root and data
// directory. The production app never changes roots based on input or a file.
#ifdef SHADOW_ROOM_PREVIEW
#define SHADOW_SETTINGS L"Software\\ShadowCat\\FacesPreview088"
#define SHADOW_DATA_FOLDER L"Shadow Faces Preview 0.5.2 (88)"
#define SHADOW_WINDOW_CLASS L"ShadowFacesWindow088"
#define SHADOW_PANEL_CLASS L"ShadowFacesPanel088"
#define SHADOW_WINDOW_TITLE L"Shadow Faces Preview 0.5.2 (88)"
#else
#define SHADOW_SETTINGS L"Software\\ShadowCat\\Companion"
#define SHADOW_DATA_FOLDER L"Shadow"
#define SHADOW_WINDOW_CLASS L"ShadowWindow"
#define SHADOW_PANEL_CLASS L"ShadowPanel"
#define SHADOW_WINDOW_TITLE L"Shadow"
#endif
