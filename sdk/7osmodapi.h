#pragma once
#include <stdint.h>

#if defined(_MSC_VER) || defined(__MINGW32__)
#define SEVENOS_MOD_IMPORT __declspec(dllimport)
#else
#define SEVENOS_MOD_IMPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Returns the number of distinct loaded mod IDs.
SEVENOS_MOD_IMPORT uint32_t SevenOS_GetModCount(void);

// Copies the zero-based mod ID into out. Returns its length excluding NUL.
// If capacity is too small, returns the required capacity including NUL.
// Returns 0 and writes an empty string for an invalid index.
SEVENOS_MOD_IMPORT uint32_t SevenOS_GetModId(uint32_t index, char* out, uint32_t capacity);

// Returns the base address of the first loaded module for id, or NULL.
SEVENOS_MOD_IMPORT void* SevenOS_FindMod(const char* id);

// Finds an exported function in any loaded DLL/ASI belonging to id, or NULL.
SEVENOS_MOD_IMPORT void* SevenOS_GetModProcAddress(const char* id, const char* export_name);

#ifdef __cplusplus
}
#endif

#undef SEVENOS_MOD_IMPORT
