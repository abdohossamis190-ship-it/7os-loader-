# 7OS Mod API

The 7OS Mod API is exposed by VIModLoader's Windows module resolver as `7osmodapi.dll`. It lets a loaded mod discover other loaded mods and resolve one of their exported functions. It does not load a mod or make an unloaded mod available.

## Mod IDs

Mods are identified by their first folder below the loader's `mods/` directory. For example, `mods/audio-framework/audio-framework.dll` has the ID `audio-framework`. A DLL/ASI placed directly in `mods/` uses its filename without the extension. IDs are compared case-insensitively. Put related modules in one folder so they share an ID.

## Using the API

Include [`sdk/7osmodapi.h`](../sdk/7osmodapi.h), then resolve the functions dynamically:

```cpp
#include "7osmodapi.h"

HMODULE api = LoadLibraryA("7osmodapi.dll");
if (api) {
    auto get_count = reinterpret_cast<SevenOS_GetModCountFn>(
        GetProcAddress(api, "SevenOS_GetModCount"));
    auto get_id = reinterpret_cast<SevenOS_GetModIdFn>(
        GetProcAddress(api, "SevenOS_GetModId"));
    auto find_mod = reinterpret_cast<SevenOS_FindModFn>(
        GetProcAddress(api, "SevenOS_FindMod"));
    auto get_export = reinterpret_cast<SevenOS_GetModProcAddressFn>(
        GetProcAddress(api, "SevenOS_GetModProcAddress"));

    // Check each pointer before calling it.
}
```

All function-pointer typedefs in the header use the Windows x64 ABI.

## Functions

- `SevenOS_GetModCount()` returns the number of unique loaded mod IDs.
- `SevenOS_GetModId(index, out, capacity)` copies the ID at `index` into `out`. On success it returns the ID length excluding the null terminator. If the buffer is too small, it returns the required capacity including the terminator. An invalid index returns 0 and clears `out[0]` when possible.
- `SevenOS_FindMod(id)` returns the base address of the first loaded module with that ID, or null.
- `SevenOS_GetModProcAddress(id, export_name)` returns the address of a matching exported function in a loaded module with that ID, or null.

Check all returned pointers before use. Resolve optional exports at runtime rather than assuming another mod is installed. Mod-to-mod calls are direct function calls: both mods must agree on the function ABI and data layout.

## Limitations

- Only successfully loaded DLL/ASI modules are visible.
- The API does not declare dependencies or enforce dependency-aware load order.
- IDs are based on folder names, not manifest metadata.
- Duplicate DLL basenames can still collide in Windows-style module lookup.
- An ID can identify multiple modules in one folder; `SevenOS_FindMod` returns the first match, while `SevenOS_GetModProcAddress` searches matching modules until it finds the requested export.
