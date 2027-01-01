#pragma once
// Keep the manifest version and the first line of Readme.txt in sync.
// The app, its Windows version resources and the updater all use this file.
#define SHADOW_MAJOR 0
#ifdef SHADOW_ROOM_PREVIEW
#define SHADOW_MINOR 7
#define SHADOW_PATCH 0
#define SHADOW_BUILD 138
#else
#define SHADOW_MINOR 7
#define SHADOW_PATCH 1
#define SHADOW_BUILD 150
#endif
#define SHADOW_STR_IMPL(x) #x
#define SHADOW_STR(x) SHADOW_STR_IMPL(x)
#define SHADOW_NUMBER SHADOW_MAJOR,SHADOW_MINOR,SHADOW_PATCH,SHADOW_BUILD
// Pin the offline pack and range requests to the release catalog.
#ifndef SHADOW_ROOM_PREVIEW
#define SHADOW_PET_VERSION "0.7.1"
#else
#define SHADOW_PLAYROOM_PET_VERSION "0.7.0"
#define SHADOW_PET_VERSION SHADOW_PLAYROOM_PET_VERSION
#endif
#define SHADOW_BASE_VERSION SHADOW_STR(SHADOW_MAJOR) "." SHADOW_STR(SHADOW_MINOR) "." SHADOW_STR(SHADOW_PATCH)
#if defined(SHADOW_FOURTH)
#define SHADOW_VERSION SHADOW_BASE_VERSION "." SHADOW_STR(SHADOW_FOURTH)
#elif SHADOW_PATCH || SHADOW_MAJOR == 0
#define SHADOW_VERSION SHADOW_BASE_VERSION
#else
#define SHADOW_VERSION SHADOW_STR(SHADOW_MAJOR) "." SHADOW_STR(SHADOW_MINOR)
#endif
#define SHADOW_LABEL SHADOW_VERSION " (" SHADOW_STR(SHADOW_BUILD) ")"
