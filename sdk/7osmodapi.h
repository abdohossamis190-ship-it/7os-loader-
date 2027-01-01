#pragma once
#include <stdint.h>

// 7OS Loader inter-mod API. Function pointers use the Windows x64 ABI.
typedef uint32_t (*SevenOS_GetModCountFn)(void);
typedef uint32_t (*SevenOS_GetModIdFn)(uint32_t index, char* out, uint32_t capacity);
typedef void* (*SevenOS_FindModFn)(const char* id);
typedef void* (*SevenOS_GetModProcAddressFn)(const char* id, const char* export_name);
