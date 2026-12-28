#pragma once
// The local room preview has a separate executable, registry root and data
// directory. The production app never changes roots based on input or a file.
#ifdef SHADOW_ROOM_PREVIEW
#define SHADOW_SETTINGS L"Software\\ShadowCat\\RoomPreview044"
#define SHADOW_DATA_FOLDER L"Shadow Room Preview 0.4.4"
#define SHADOW_WINDOW_CLASS L"ShadowRoomPreviewWindow"
#define SHADOW_PANEL_CLASS L"ShadowRoomPreviewPanel"
#define SHADOW_WINDOW_TITLE L"Shadow Room Preview"
#else
#define SHADOW_SETTINGS L"Software\\ShadowCat\\Companion"
#define SHADOW_DATA_FOLDER L"Shadow"
#define SHADOW_WINDOW_CLASS L"ShadowWindow"
#define SHADOW_PANEL_CLASS L"ShadowPanel"
#define SHADOW_WINDOW_TITLE L"Shadow"
#endif
