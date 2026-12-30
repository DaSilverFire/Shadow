#pragma once
// The local room preview has a separate executable, registry root and data
// directory. The production app never changes roots based on input or a file.
#ifdef SHADOW_ROOM_PREVIEW
#define SHADOW_SETTINGS L"Software\\ShadowCat\\DragPreview116"
#define SHADOW_DATA_FOLDER L"Shadow Drag Preview 0.6.0 (116)"
#define SHADOW_WINDOW_CLASS L"ShadowDragWindow116"
#define SHADOW_PANEL_CLASS L"ShadowDragPanel116"
#define SHADOW_WINDOW_TITLE L"Shadow Drag Preview 0.6.0 (116)"
#else
#define SHADOW_SETTINGS L"Software\\ShadowCat\\Companion"
#define SHADOW_DATA_FOLDER L"Shadow"
#define SHADOW_WINDOW_CLASS L"ShadowWindow"
#define SHADOW_PANEL_CLASS L"ShadowPanel"
#define SHADOW_WINDOW_TITLE L"Shadow"
#endif
