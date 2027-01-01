#pragma once
#include <stdint.h>

#if defined(__GNUC__) || defined(__clang__)
#define SEVENOS_MS_ABI __attribute__((ms_abi))
#else
#define SEVENOS_MS_ABI
#endif

// Resolve these names from 7osmodapi.dll with LoadLibraryA/GetProcAddress.
// Function pointers use the Windows x64 ABI.
typedef uint32_t (SEVENOS_MS_ABI *SevenOS_GetModCountFn)(void);
typedef uint32_t (SEVENOS_MS_ABI *SevenOS_GetModIdFn)(uint32_t index, char* out, uint32_t capacity);
typedef void* (SEVENOS_MS_ABI *SevenOS_FindModFn)(const char* id);
typedef void* (SEVENOS_MS_ABI *SevenOS_GetModProcAddressFn)(const char* id, const char* export_name);
