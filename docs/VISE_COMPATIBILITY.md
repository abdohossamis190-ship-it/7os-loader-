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

## PS5 implementation findings

The existing phone-icon path is a useful reference implementation, but it is not yet a drop-in VISE Game UI backend:

- The legacy 7OS/VISE compatibility table already exposes `phoneAppAdd`, `phoneAppRemove`, `phoneAppShown`, `phoneHomeApps`, `phoneHomeStatus`, `phoneHomeGeneration`, `phoneFocusedApp`, `phoneScreenShow`, `phoneScreenOpen`, and layer drawing functions. These are 7OS-specific calls, not the standard `vise_gameui_api_v1` callbacks used by upstream phone-kit.
- A small bridge improvement now exposes `phoneAppIconAdd`: it accepts a readable 128x128 RGBA8 pixel buffer, creates a bounded icon in the existing 16-slot phone atlas, enables that atlas, requests the GTA picture-store replacement hook, and returns the icon key for `phoneAppAdd`. It rejects null or unreadable buffers, yields through the PE thread scheduler during conversion, and returns 0 if the atlas cannot accept the icon.
- The legacy PE compatibility layer now also exposes `phoneAppPoll(id)`. It consumes one queued launch for a registered app (1 = launch, 0 = none pending, -1 = unavailable or unknown ID). A launch is queued when the phone reports a selection from a registered app's current home focus; temporary exit selections are excluded. Repeated peeks of the same event buffer are deduplicated by its event index. A fresh focus event for that app resets the fingerprint so it can be launched again on a later visit.
- The import declarations are collected in `sdk/7osphoneapi.h` for PE/ASI plugins importing from the built-in `ViceHook.dll` module. This is a 7OS compatibility API, not the standard VISE `vise_gameui_api_v1` table.
- `tests/mods/PhoneAppDemo.c` is a small PE sample that registers an icon, polls its launch, and draws a test screen through the existing phone layer. CI links it against a generated `ViceHook.dll` import library; this verifies the import surface and build, not in-game behavior.
- Current limitation: the PS5 phone tile writer still writes a zero text-label hash. Icons and launch polling are bridged, but custom app labels are not yet implemented. The VISE Game UI table remains explicitly unavailable until the title text and picture-store callbacks are verified.
- This does not make the standard VISE `phone_app_add` callback available, does not provide arbitrary named pictures or custom text labels, and does not provide a browser/WebView runtime. The phone-kit Windows WebView2 host and Luau runtime therefore cannot be loaded unchanged on PS5.

- `host/ui/app_icons.cpp` currently accepts BC7-compressed 128x128 icons, allocates from a fixed 16-icon atlas, and publishes that atlas through the GTA picture-store hook. The atlas is written while the phone is open and restored when it closes.
- VISE `picture_rgba` accepts named RGBA8 images with caller-supplied dimensions. Supporting it requires a separate bounded image registry, RGBA-to-BC7 conversion, stable name-to-picture records, texture lifetime management, and a publication path that is not tied to the phone being open. Reusing the fixed phone atlas unchanged would impose the wrong size, capacity, naming, and lifetime rules.
- `host/core/phone.cpp` already resolves phone tile labels through the game's label-text function. That is a read path for phone labels, not a general text-override mechanism. It does not currently provide VISE `text_set` or `text_clear` semantics.
- The game label lookup is supplied as a build-specific address. Before hooking it, the implementation must establish the exact PS5 function signature, calling convention, thread constraints, return-string lifetime, and safe handling of hashes owned by the title or VISE.

A first storage-layer step is now implemented in `host/ui/made_images.*`: a bounded name-to-image registry reuses the existing RGBA-to-BC7 encoder and returns stable image IDs for repeated names. It accepts up to 64 names of at most 127 bytes, while the existing image dimension limits and double-buffered encoded storage remain in force. The registry is already consumed by `host/ui/images.cpp`: named images can be uploaded into the loader's existing runtime image sheet and drawn by the 7OS overlay through `image_part`. This confirms that RGBA-to-BC7 conversion and overlay texture residency are reusable. It does **not** publish those images into GTA's native picture store, and the overlay image ID is not a substitute for a GTA picture handle. The remaining work is a separate bridge from the named registry and runtime sheet to the verified `PictureGame` store/texture-dictionary path, including update and removal lifetime rules. This is only the host-side storage and overlay-rendering path; it does not make `picture_rgba` available to plugins.

## Upstream VISE code that can be reused

The upstream source was checked at revision `83b36ecc9038ea118273c15dbfa5c3440bc69a29`:

- `core/src/game_ui.cpp` contains the reusable Game UI behavior: RGBA input validation, picture-name/key generation, bounded picture records, replacement/release rules, radio station bookkeeping, and the double-buffered text-set logic.
- `core/include/vise/game_ui_runtime.hpp` separates that behavior from game-specific operations through the `GameUiGame` callback table. The picture path needs a title picture store, texture creation, dictionary insertion/registration, holder counts, removal, and texture release. The text path needs a verified title text-exists check and a working lookup hook.
- `hosts/test-host/game_ui_tests.cpp` and the upstream test host provide a model for testing the shared behavior against fake game callbacks before enabling a real title backend.
- `docs/ui/c-abi.md` and `docs/ui/README.md` define the API contract and the current upstream feature boundaries.

This is a useful shortcut: we do not need to invent the API's validation, keying, bookkeeping, or lifetime rules. We should port those shared parts and supply PS5 implementations for the callback table. We must not copy the PC profile's addresses or memory layouts: upstream's picture-store comment and Game UI implementation are tied to its Windows game image/profile, and those values are not PS5 offsets.

The immediate porting order is:
1. Extract or adapt the platform-independent picture bookkeeping and validation, preserving the VISE ABI and bounded ownership rules.
2. Implement the PS5 picture-store callbacks only after the target build's object layout, function signatures, locking, and holder-count behavior are verified.
3. Port the generic text-set double-buffer logic, then connect it to a PS5-verified text lookup hook and title-owned-hash check.
4. Port radio station publication only after the PS5 radio registry and texture-hash consumer are verified.
5. Run fake-backend tests, PS5 build tests, then in-game tests before setting any availability flag.

Accordingly, `picture_rgba` and `text_set`/`text_clear` remain disabled until their PS5 callbacks exist. The next safe coding step is to port the shared runtime behavior behind fakeable callbacks, not to guess at the PS5 game's internal addresses.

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


## Audio-mod compatibility

The current audio building blocks and their limits are documented in [AUDIO_MOD_COMPATIBILITY.md](AUDIO_MOD_COMPATIBILITY.md). In particular, the existing PCM mixer and Windows-style playback shims are not equivalent to AuxVI's process-loopback capture or its GTA radio-deck integration. A plugin must not be labelled AuxVI-compatible until those game-facing paths are implemented and tested on the target PS5 game build.
