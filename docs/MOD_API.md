# 7OS Mod API

All loose mod DLL and ASI files are discovered recursively below
`/data/7osloader/mods/`. A mod can keep its files in a dedicated subfolder:

```text
/data/7osloader/mods/
  audio-framework/
    audio-framework.dll
  vi-radio/
    vi-radio.asi
```

A mod's ID is its first folder name below `mods/`. A loose file directly in
`mods/` uses its filename without the extension as its ID. IDs are
case-insensitive. Put related files for one mod in the same subfolder so they
share one identity.

## Import library

Include [`sdk/7osmodapi.h`](../sdk/7osmodapi.h), load `7osmodapi.dll` with `LoadLibraryA`, and resolve the four function pointers with `GetProcAddress`:

```cpp
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Number of distinct mod IDs currently loaded.
uint32_t SevenOS_GetModCount(void);

// Gets the zero-based mod ID. Returns its character count excluding NUL.
// If capacity is too small, returns the required capacity including NUL.
// Returns 0 and writes an empty string for an invalid index.
uint32_t SevenOS_GetModId(uint32_t index, char* out, uint32_t capacity);

// Returns the base address of the first loaded module belonging to id,
// or NULL if the mod is not loaded.
void* SevenOS_FindMod(const char* id);

// Finds a named PE export in any loaded DLL/ASI belonging to id.
// Returns NULL if the mod or export is unavailable.
void* SevenOS_GetModProcAddress(const char* id, const char* export_name);

#ifdef __cplusplus
}
#endif
```

Use `SevenOS_GetModProcAddress` to discover optional features instead of
assuming another mod is installed. Check for NULL before calling an export.
The API exposes only modules that have successfully loaded. The header provides function-pointer typedefs; resolve the exported names dynamically rather than relying on a separate import library.

## Current limitations

- The loader discovers nested DLL/ASI files, but dependency declarations and
  dependency-aware load ordering are not implemented yet. Current load order is
  alphabetical by virtual path.
- Mod IDs come from folder names; `mod.json` manifests, display names,
  versions, version constraints and compatibility declarations are not
  implemented yet.
- Duplicate DLL basenames can still collide with Windows-style module lookup.
  Keep shared libraries uniquely named until per-mod dependency isolation is
  added.
- Mod-to-mod calls are direct exported-function calls. Mods must agree on the
  function ABI and data structure versions.
