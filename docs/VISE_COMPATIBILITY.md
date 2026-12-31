# VISE compatibility on PS5

This document describes the current compatibility boundary for Windows VISE plugins loaded by 7OS Loader. A plugin being a valid PE DLL or `.asi` file does **not** mean that its Windows APIs, GTA PC hooks, or user-interface integration will work on PS5.

## Compatibility levels

- **Loader-compatible:** the PE image can be discovered and loaded, and it exports the VISE entry point.
- **Host-API-compatible:** the plugin uses VISE host callbacks that 7OS implements.
- **Game-compatible:** every game-specific native, hook, UI surface, and asset format used by the plugin has a verified PS5 implementation.
- **Feature-compatible:** the plugin's external dependencies (for example audio playback or network services) also have working PS5 equivalents.

A plugin should only be described as working when it reaches the level required by its actual features.

## Current VISE host support

| Area | Current status | Notes |
|---|---|---|
| Plugin entry point | Implemented | Loads plugins exporting `vise_plugin_init`. |
| Script ticks | Implemented | Runs registered tick callbacks. |
| Events | Implemented | Includes deferred delivery and bounded queueing. |
| Keyboard callbacks | Implemented | Uses the host keyboard handler. |
| Script fibers and waits | Implemented | Runs registered script callbacks on the game thread. |
| Native calls | Implemented with limits | Native names are resolved against the bundled VISE native map; only supported host natives should be assumed usable. |
| HUD and overlay drawing | Partial | Rectangles, lines, text, clipping, and canvas-backed images are implemented. |
| LuaU UI widgets | Partial | Text and image paths exist; several interactive widgets and backdrop operations are currently no-ops. |
| Hooks | Restricted | Only known, allow-listed PC image RVAs can be hooked. This is not arbitrary PS5 game-code hooking. |
| Pause-menu entries | Unavailable | Registration returns `VISE_ERR_NOT_SUPPORTED`. |
| VISE Game UI API | Unavailable | A versioned table is returned with `available = 0`; Game UI callbacks are intentionally null until backed by verified PS5 implementations. |

The VISE Game UI table includes ABI layout checks for the `picture_rgba`, `text_set`, and `text_clear` offsets used by AuxVI 0.10.5. These checks protect the interface layout; they do not implement those functions.

## AuxVI / Spotify status

AuxVI is a useful first compatibility target, but it is not just a generic VISE script:

- Its Game UI integration expects `picture_rgba`, `text_set`, and `text_clear`.
- Its playback path depends on Windows media/audio components.
- Its radio integration uses PC-specific GTA behavior and hooks.

The current PS5 build deliberately reports the Game UI backend as unavailable. It must not advertise AuxVI or Spotify as working until the game UI functions, radio integration, and audio backend have real PS5 implementations and pass runtime testing.

## How new plugins will be evaluated

For each candidate plugin:

1. Check its PE imports and required Windows DLL/API calls.
2. Check which VISE host callbacks and optional VISE interfaces it requests.
3. Identify game-specific native IDs, PC RVAs, and asset formats.
4. Map each requirement to an existing PS5 implementation or mark it unsupported.
5. Add automated ABI/loader tests where possible.
6. Run the plugin in-game and verify each advertised feature before marking it compatible.

## Implementation priorities

1. Expand and test reusable VISE host-API coverage without changing the loader's existing mod-install behavior.
2. Implement Game UI functions only when the PS5 game-side storage and lookup behavior is understood and verified for the supported title build.
3. Build separate PS5-native backends for platform dependencies such as audio.
4. Maintain a per-plugin compatibility record so unsupported dependencies are visible instead of silently pretending to work.

The goal is broad compatibility through shared, reusable PS5 implementations. It is not possible to guarantee that every PC plugin will work unchanged: plugins that depend on Windows-only services or PC-specific game internals will still need individual ports.
