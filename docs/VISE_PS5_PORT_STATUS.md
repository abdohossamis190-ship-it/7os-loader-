# VISE compatibility on PS5

## Current implementation

The PS5 build currently exposes a **7OS-specific phone compatibility bridge** to PE plugins through the built-in `ViceHook.dll` imports in `sdk/7osphoneapi.h`.

Available phone operations:

- Create a phone icon from a 128x128 RGBA8 image.
- Register, remove, and query a custom phone tile.
- Poll and consume a tile launch event.
- Read the stock home-app list, flags, and home-list generation.
- Read focused-app and home-grid focus state.
- Show or hide a 7OS-rendered phone screen.

The current implementation has a maximum of 14 registered phone apps and a 16-slot icon atlas. A phone tile currently receives a zero label hash, so custom app labels are not yet rendered.

The VISE core now exposes an additive 7OS-specific `vise_core_get_ps5_phone_api_v1` table. It provides bounded icon creation, app registration/removal, launch polling, visibility queries, phone-layer allocation/drawing/release, screen show/hide, phone-open state, and home-grid focus. This extension does not claim upstream Game UI compatibility; the standard `vise_gameui_api_v1` remains unavailable. CI also builds a VISE-native phone plugin fixture that imports this table, registers an app, and draws its phone screen through the bridge.

## Not yet compatible

This is **not** the upstream `vise_gameui_api_v1` implementation. In particular, the PS5 build does not currently provide:

- The standard VISE Game UI API table or its full status/error contract.
- The PC VISE phone app lifecycle, clone, paging, and overlay semantics.
- A WebView2-equivalent HTML/CSS/JavaScript renderer.
- PC-specific Windows hooks, process management, or PC title addresses.

A PC VISE plugin is not automatically PS5-compatible just because it imports a phone function with a similar name. It must use the 7OS bridge or be ported to the PS5 host APIs and renderer.

## Next porting milestones

1. Add a PS5-owned label registration and lookup path for custom phone tiles.
2. Extend the versioned VISE phone subset with custom labels and verified input delivery.
3. Implement a PS5 renderer and input path for phone app content.
4. Add lifecycle, multi-app, and failure-path tests before expanding the supported API surface.

A successful CI build verifies compilation and linking only. Runtime compatibility must still be tested in GTA VI on the target PS5 build.
