# VISE compatibility on PS5

## Current implementation

The PS5 build exposes a 7OS-specific phone compatibility bridge to PE plugins through the built-in ViceHook.dll imports in sdk/7osphoneapi.h.

The additive VISE extension is obtained through vise_core_get_ps5_phone_api_v1 and currently supports:
- Creating a phone icon from a 128x128 RGBA8 image.
- Registering, removing, and querying custom phone tiles.
- Polling and consuming a tile launch event. Phone selection notifications use a bounded 16-entry queue so rapid selections are not silently overwritten; queue overflow is counted and logged.
- Removing a registered app clears its pending focus/current-app state. The phone screen records which app last showed its layer and releases that layer when that app is removed.
- Phone rendering tracks target discovery, missing targets, render-target failures, and fallback frames, with periodic aggregate diagnostics when failures occur. Phone render callbacks taking 8 ms or longer are also counted and reported periodically with the slowest observed duration.
- Allocating, drawing to, and releasing 7OS screen layers.
- Showing or hiding a custom screen on the GTA phone.
- Querying phone-open state and home-grid focus.
- Drawing calls reject non-finite or out-of-range coordinates; rectangles reject negative dimensions, and text rejects invalid sizes before reaching game draw natives.
- Phone text reads are capped at 511 bytes and reject pointer-range overflow before byte-wise reads.
- Phone text rendering validates UTF-8 (including overlong, truncated, surrogate, and out-of-range sequences) and rejects unsupported control bytes before calling the game renderer.
- The custom phone icon atlas checks the live texture again immediately before writing; if the game replaces or temporarily loses the texture, the write is skipped and retried after it becomes available.
- Reset restores the saved game atlas only when the live texture still matches the buffer previously modified by the loader, and rejects null icon image inputs.

Plugin memory reads and writes in this bridge are routed through the guarded PE memory helpers. The current implementation has a maximum of 14 registered phone apps and a 16-slot icon atlas. Custom tile labels are not yet rendered.

CI builds a VISE-native test plugin that imports the versioned table, registers a tile, receives launch events, and draws a test screen through the phone layer. The test procedure is in tests/mods/VISE_PHONE_TEST.md.

## Runtime stability safeguards

The VISE host applies bounded resource budgets and explicit cleanup:
- At most 32 registered callback slots per plugin, within the 160-slot host-wide pool.
- At most 32 deferred events and 256 KiB of queued event data per plugin.
- A 256-event and 1 MiB host-wide deferred-event ceiling.
- Deferred events owned by a plugin are discarded when that plugin fails initialization.
- Failed plugin initialization releases its registered callbacks and hooks.
- If the game-thread runner cannot start, discovered plugins are stopped and their queued events, callbacks, and hooks are released.
- Callback dispatch snapshots slot generations so registrations made during a dispatch are not invoked until a later dispatch cycle.
- Tick, HUD, keyboard, and event callbacks taking 50 ms or longer produce rate-limited slow-callback diagnostics.

The PE thread layer also registers TLS images transactionally: if allocating a thread's TLS block fails, allocations from that attempted registration are rolled back and the image is not published to the TLS module table.

These are resource and lifecycle safeguards, not process-level crash isolation. A native plugin callback that faults or blocks can still affect the game process. The host does not yet provide safe hot-unload, automatic dependency resolution, or per-plugin memory accounting for allocations made inside third-party code.

## Not yet compatible

This is not the upstream vise_gameui_api_v1 implementation. In particular, the PS5 build does not currently provide:
- The standard VISE Game UI API table or its full status/error contract.
- The PC VISE phone app lifecycle, clone, paging, and overlay semantics.
- A WebView2-equivalent HTML/CSS/JavaScript renderer.
- PC-specific Windows hooks, process management, or PC title addresses.
- A verified touch/controller input API for custom phone screens.

A PC VISE plugin is not automatically PS5-compatible just because it imports a phone function with a similar name. It must use the 7OS bridge or be ported to the PS5 host APIs and renderer.

## Remaining porting milestones

1. Add a PS5-owned label registration and lookup path for custom phone tiles. Custom labels remain unsupported; the current game tile label field still uses the game's own localization lookup.
2. Verify phone selection queue delivery and app-specific launch polling on the target console; add a documented two-app isolation test plugin.
3. Test app removal, screen-layer cleanup, repeated launches, multiple apps, and failure paths on the target console.
4. Expand the supported VISE API only when each added capability has a real PS5 implementation and tests.

A successful CI build verifies compilation and linking only. Runtime compatibility must still be tested in GTA VI on the target PS5 build.