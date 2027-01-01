![7OS Loader](7os-logo.png)

# 7OS Loader

**Experimental PS5 homebrew loader and compatibility layer for GTA VI mods.**

7OS Loader is a work-in-progress project for loading compatible Windows PE mods and VISE plugins in a jailbroken PS5 environment. It provides a PS5-side host layer for selected mod and VISE APIs. It does **not** make every GTA PC mod or Windows VISE plugin work unchanged.

> [!WARNING]
> This project is experimental. Features are incomplete and in-game behavior can differ from what a successful build or plugin-load message suggests. Back up your saves before testing, use mods offline, and do not use this project with GTA Online.

## What it currently provides

- Discovers DLL and ASI mod files under the console mods directory, including nested mod folders.
- Supports USB-based mod discovery from `GTAVI-MODS/mods/`; USB scanning is read-only, and installation is performed manually.
- Copies new or changed USB mod files to the console during manual installation.
- Provides per-mod enable/disable controls and mod-to-mod exports through the 7OS Mod API.
- Includes a partial VISE host implementation for plugin entry points, script ticks, events, keyboard callbacks, script fibers, selected native calls, and limited drawing APIs.
- Includes a 7OS-specific phone bridge and a test plugin. Phone app rendering and other in-game UI behavior are still under development and must be verified on-console.

See [the Mod API](docs/MOD_API.md) for mod IDs and mod-to-mod exports, and [VISE compatibility](docs/VISE_COMPATIBILITY.md) for supported APIs and known limitations.

## Build

1. Open the repository's [Actions](../../actions) page.
2. Select the latest successful `build-loader` workflow run for the branch you want to test.
3. Download the artifact named **loader** for the ELF, or **ps5-vise-phone-test-package** for the ELF plus the VISE phone test plugin and install notes.
4. Use artifacts from the same workflow run so the loader and test plugin match.

A green Actions run confirms that the automated build and included checks passed. It does **not** prove that every mod or phone UI feature works in-game.

## Install and test

For the VISE phone bridge test package:

1. Extract the package.
2. Copy the included `GTAVI-MODS` folder to the root of a USB drive. Keep the test plugin at `GTAVI-MODS/mods/VisePhonePlugin.dll`.
3. Enable your PS5 jailbreak and start the payload listener.
4. Send `7OSML.elf` to the PS5 payload listener on port `9021`.
5. Launch GTA VI, open the in-game phone, and check for the VISE test tile.
6. Select the tile and check whether the test screen appears. A loaded-plugin message alone does not confirm that the UI rendered correctly.

For normal USB mod discovery, place mod files under `GTAVI-MODS/mods/`. The loader scans this directory without modifying the USB contents. Use the loader's manual install controls to copy mods to the console.

## Diagnostics and bug reports

The loader writes its diagnostic log to:

```text
/data/7osloader/7OSML.log
```

When reporting a problem, include:
- The PS5 firmware and jailbreak/payload environment.
- The exact loader build or Git commit tested.
- The mod or plugin name and version, if known.
- What you expected and what actually happened.
- The relevant section of `7OSML.log`.

Review the log for personal information before attaching it. [Open a GitHub issue](../../issues/new/choose).

## Compatibility notes

Compatibility is feature-specific. A plugin may load successfully while some of its requested APIs, game hooks, assets, audio, or UI functions remain unavailable. PC-specific addresses and Windows services cannot be assumed to work on PS5. Check the [VISE compatibility notes](docs/VISE_COMPATIBILITY.md) before treating a plugin as supported.

## Credits and licence

This project is a modified version of [VIModLoader](https://github.com/flashierpeak/VIModLoader) by flashierpeak, changed in December 2026. Licensed under GPL-3.0; see [LICENSE](LICENSE). Third-party components are listed in [THIRD-PARTY.md](THIRD-PARTY.md).

7OS Loader is an independent community project and is not affiliated with Rockstar Games, Take-Two Interactive, or Sony.
