# VISE compatibility on PS5

## Current implementation

The PS5 build exposes a 7OS-specific phone compatibility bridge to PE plugins through the built-in ViceHook.dll imports in sdk/7osphoneapi.h.

The additive VISE extension is obtained through vise_core_get_ps5_phone_api_v1 and currently supports:
- Creating a phone icon from a 128x128 RGBA8 image.
- Registering, removing, and querying custom phone tiles.
- Polling and consuming a tile launch event.
- Allocating, drawing to, and releasing 7OS screen layers.
- Showing or hiding a custom screen on the GTA phone.
- Querying phone-open state and home-grid focus.

Plugin memory reads and writes in this bridge are routed through the guarded PE memory helpers. The current implementation has a maximum of 14 registered phone apps and a 16-slot icon atlas. Custom tile labels are not yet rendered.

CI builds a VISE-native test plugin that imports the versioned table, registers a tile, receives launch events, and draws a test screen through the phone layer. The test procedure is in tests/mods/VISE_PHONE_TEST.md.

## Not yet compatible

This is not the upstream vise_gameui_api_v1 implementation. In particular, the PS5 build does not currently provide:
- The standard VISE Game UI API table or its full status/error contract.
- The PC VISE phone app lifecycle, clone, paging, and overlay semantics.
- A WebView2-equivalent HTML/CSS/JavaScript renderer.
- PC-specific Windows hooks, process management, or PC title addresses.
- A verified touch/controller input API for custom phone screens.

A PC VISE plugin is not automatically PS5-compatible just because it imports a phone function with a similar name. It must use the 7OS bridge or be ported to the PS5 host APIs and renderer.

## Remaining porting milestones

1. Add a PS5-owned label registration and lookup path for custom phone tiles.
2. Add and verify phone-app input/event delivery.
3. Test app removal, screen-layer cleanup, repeated launches, multiple apps, and failure paths on the target console.
4. Expand the supported VISE API only when each added capability has a real PS5 implementation and tests.

A successful CI build verifies compilation and linking only. Runtime compatibility must still be tested in GTA VI on the target PS5 build.