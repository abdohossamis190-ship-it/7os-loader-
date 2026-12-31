# VISE PS5 phone bridge test

This test checks the first usable VISE-to-7OS phone path. It does not test arbitrary Windows VISE plugins or the upstream WebView2 phone renderer.

## Files

Download the loader and vise-phone-plugin artifacts from the same successful GitHub Actions run. The plugin artifact contains VisePhonePlugin.dll.

## Install

1. Use the loader ELF from that exact Actions run.
2. Put VisePhonePlugin.dll in the loader's scanned root mods directory: /7osloader/mods/VisePhonePlugin.dll.
3. Keep the filename and directory spelling unchanged.
4. Start 7OS and launch GTA VI normally.

## Expected result

1. The GTA phone home grid should gain a custom icon tile. Its text label is not implemented yet, so a blank/default label is expected.
2. Select the tile.
3. The phone screen should show “VISE API is running” and “PS5 phone bridge test”.
4. Return to the phone home grid or close the phone. The custom screen should disappear.
5. Select the tile again. The launch should be received again and the screen should reappear.

The loader log should include a VISE startup line identifying 7OS VISE Phone Test 1.0.0.

## Report

If any step fails, preserve the loader log and report the last visible step. In particular, distinguish:
- DLL not found or failed to map.
- VISE plugin entry rejected.
- Tile not registered or not visible.
- Tile visible but launch not received.
- Launch received but screen not drawn.
- Screen not cleared when returning home.

A passing PC build or CI run is not proof of PS5 runtime success. This test is specifically for the target console.