#pragma once
#include <stdint.h>

/*
 * 7OS phone compatibility imports for PE/ASI plugins.
 * These symbols are resolved from the loader's built-in ViceHook.dll module.
 * phoneAppIconAdd accepts exactly 128x128 tightly packed RGBA8 bytes.
 */
#if defined(_MSC_VER)
#define SEVENOS_VICEHOOK_IMPORT __declspec(dllimport)
#elif defined(__GNUC__) && defined(_WIN32)
#define SEVENOS_VICEHOOK_IMPORT __attribute__((dllimport))
#else
#define SEVENOS_VICEHOOK_IMPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*SevenOS_ScriptMainFn)(void);
SEVENOS_VICEHOOK_IMPORT void scriptRegister(void* module, SevenOS_ScriptMainFn main);
SEVENOS_VICEHOOK_IMPORT void scriptWait(uint32_t milliseconds);
SEVENOS_VICEHOOK_IMPORT int layerBegin(int layer_id);
SEVENOS_VICEHOOK_IMPORT void layerEnd(void);
SEVENOS_VICEHOOK_IMPORT void layerFree(int layer_id);
SEVENOS_VICEHOOK_IMPORT void drawRect(float x, float y, float width, float height, uint32_t rgba);
SEVENOS_VICEHOOK_IMPORT void drawText(const char* text, float x, float y, float size, uint32_t rgba, int align);

SEVENOS_VICEHOOK_IMPORT uint64_t phoneAppIconAdd(const uint8_t* rgba128);
SEVENOS_VICEHOOK_IMPORT int phoneAppAdd(uint32_t id, uint64_t icon_key);
SEVENOS_VICEHOOK_IMPORT int phoneAppRemove(uint32_t id);
SEVENOS_VICEHOOK_IMPORT int phoneAppShown(uint32_t id);
/* 1 = consume one launch, 0 = no pending launch, -1 = unavailable/not registered. */
SEVENOS_VICEHOOK_IMPORT int phoneAppPoll(uint32_t id);
SEVENOS_VICEHOOK_IMPORT int phoneHomeApps(uint32_t* ids, int capacity);
SEVENOS_VICEHOOK_IMPORT int phoneHomeStatus(uint32_t* ids, uint32_t* flags, int capacity);
SEVENOS_VICEHOOK_IMPORT int phoneHomeGeneration(void);
SEVENOS_VICEHOOK_IMPORT uint32_t phoneFocusedApp(void);
/* Nonzero while a tile is focused on the phone home grid; zero inside an app. */
SEVENOS_VICEHOOK_IMPORT uint32_t phoneHomeFocus(void);
SEVENOS_VICEHOOK_IMPORT int phoneScreenShow(int layer_id);
SEVENOS_VICEHOOK_IMPORT int phoneScreenOpen(void);

#ifdef __cplusplus
}
#endif

#undef SEVENOS_VICEHOOK_IMPORT
