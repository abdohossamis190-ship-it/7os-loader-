![7os Loader](7os-logo.png)

# 7os Loader

Run PC mods for GTA VI on a jailbroken PS5.

- Mods go in `/data/7osloader/mods/`, or in `7osloader/mods/` on a USB drive
- DLL and ASI mods are discovered recursively; see [the mod API](docs/MOD_API.md) for mod IDs and mod-to-mod exports
- See [VISE compatibility](docs/VISE_COMPATIBILITY.md) for supported PC plugin APIs and current limitations
- USB mods are copied to the console (only new or changed files)
- Red and black mods page in Media

## Use it

1. Open **Actions**, pick the latest green run and download **loader**.
2. Restart the console and re-enable your jailbreak.
3. Send `7osLoader.elf` to port 9021.
4. Wait for the notice, then open the game.

Beta: back up your saves and do not go online with mods.

## Credits and licence

A modified version of [VIModLoader](https://github.com/flashierpeak/VIModLoader) by flashierpeak, changed in December 2026. Licensed under GPL-3.0, see [LICENSE](LICENSE). Third-party parts are listed in [THIRD-PARTY.md](THIRD-PARTY.md). Not affiliated with Rockstar Games, Take-Two or Sony.
